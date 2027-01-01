#pragma once
// EPGStation / Mirakurun の応答JSONから State への変換 (通信方法には依存なし)
#include <ArduinoJson.h>
#include <algorithm>
#include <climits>
#include <map>
#include "../model/state.h"
#include "text.h"

namespace api {
// numberは並び順。地上波はリモコンの番号、ほかはサービスID
struct Channel { std::string label, name, type, channel; int serviceType = 0, number = 0; };
using Channels = std::map<int64_t, Channel>;
using Schedule = std::map<int64_t, Program>;  // チャンネルID → 放送中の番組

constexpr int64_t NETWORK_ID_UNIT = 100000;  // チャンネルID = networkId * 100000 + serviceId
constexpr int64_t MS_PER_SEC = 1000;

template <class Input>
bool parse(Input& in, JsonDocument& doc, const char* filterJson) {
  JsonDocument filter;
  deserializeJson(filter, filterJson);
  constexpr int MAX_DEPTH = 20;
  auto err = deserializeJson(doc, in, DeserializationOption::Filter(filter),
                             DeserializationOption::NestingLimit(MAX_DEPTH));
  return !err;
}

template <class Input> bool channels(Input& in, Channels& out) {
  JsonDocument d;
  if (!parse(in, d, R"([{"id":true,"serviceId":true,"halfWidthName":true,"remoteControlKeyId":true,"channelType":true,"channel":true,"type":true}])")
      || !d.is<JsonArray>()) return false;
  Channels m;
  for (JsonObject c : d.as<JsonArray>()) {
    const char* type = c["channelType"] | "";
    int key = c["remoteControlKeyId"] | 0, sid = c["serviceId"] | 0;
    constexpr size_t BUFFER = 16;
    constexpr int CHANNEL_RANGE = 1000;  // BSとCSの表示は下3桁
    char b[BUFFER];
    if (!strcmp(type, "GR") && key) snprintf(b, sizeof b, "CH%3d", key);
    else if (!strcmp(type, "BS") || !strcmp(type, "CS")) snprintf(b, sizeof b, "%s%03d", type, sid % CHANNEL_RANGE);
    else snprintf(b, sizeof b, "%5d", sid);
    int number = sid;
    if (!strcmp(type, "GR")) number = key;
    if (!number) number = INT_MAX;  // 番号のない局は末尾
    m[c["id"].as<int64_t>()] = {b, text::normalize(c["halfWidthName"] | ""), type, c["channel"] | "", c["type"] | 0, number};
  }
  out.swap(m);
  return true;
}

inline Program program(JsonObject o, const Channels& ch) {
  Program p;
  p.id = o["id"].as<int64_t>();
  p.name = text::normalize(o["name"] | "");
  p.start = o["startAt"].as<int64_t>() / MS_PER_SEC;
  p.end = o["endAt"].as<int64_t>() / MS_PER_SEC;
  p.channelId = o["channelId"].as<int64_t>();
  auto it = ch.find(p.channelId);
  if (it != ch.end()) { p.ch = it->second.label; p.station = it->second.name; }
  else p.ch = "REC";
  return p;
}

template <class Input>
bool recording(Input& in, const Channels& ch, std::vector<Program>& out) {
  JsonDocument d;
  if (!parse(in, d, R"({"records":[{"id":true,"name":true,"startAt":true,"endAt":true,"channelId":true}]})")
      || !d["records"].is<JsonArray>()) return false;
  out.clear();
  for (JsonObject o : d["records"].as<JsonArray>()) out.push_back(program(o, ch));
  return true;
}

template <class Input>
bool recorded(Input& in, const Channels& ch, std::vector<Recorded>& out) {
  JsonDocument d;
  if (!parse(in, d, R"({"records":[{"id":true,"name":true,"startAt":true,"endAt":true,"channelId":true,
      "isRecording":true,"dropLogFile":{"dropCnt":true}}]})")
      || !d["records"].is<JsonArray>()) return false;
  out.clear();
  for (JsonObject o : d["records"].as<JsonArray>()) {
    if (o["isRecording"] | false) continue;
    Recorded r;
    r.program = program(o, ch);
    JsonVariant drops = o["dropLogFile"]["dropCnt"];
    if (!drops.isNull()) r.drops = drops.as<int64_t>();
    out.push_back(r);
  }
  return true;
}

// 録画中の番組も予約一覧に含まれるため、開始済みのものは除外
template <class Input>
bool reserves(Input& in, const Channels& ch, int64_t now, std::vector<Program>& out) {
  JsonDocument d;
  if (!parse(in, d, R"({"reserves":[{"id":true,"name":true,"startAt":true,"endAt":true,"channelId":true}]})")
      || !d["reserves"].is<JsonArray>()) return false;
  out.clear();
  for (JsonObject o : d["reserves"].as<JsonArray>()) {
    Program p = program(o, ch);
    if (p.start > now) out.push_back(p);
  }
  std::sort(out.begin(), out.end(), [](const Program& a, const Program& b) { return a.start < b.start; });
  return true;
}

// EPGStationの /api/version と、Mirakurunの /api/status に共通の項目
template <class Input> bool version(Input& in, std::string& out) {
  JsonDocument d;
  if (!parse(in, d, R"({"version":true})") || !d["version"].is<const char*>()) return false;
  out = d["version"].as<const char*>();
  return true;
}

template <class Input> bool conflicts(Input& in, int& out) {
  JsonDocument d;
  if (!parse(in, d, R"({"conflicts":true})") || !d["conflicts"].is<int>()) return false;
  out = d["conflicts"];
  return true;
}

template <class Input> bool storages(Input& in, std::vector<Disk>& out) {
  JsonDocument d;
  if (!parse(in, d, R"({"items":[{"name":true,"available":true,"total":true}]})")
      || !d["items"].is<JsonArray>()) return false;
  out.clear();
  for (JsonObject o : d["items"].as<JsonArray>())
    out.push_back({text::normalize(o["name"] | ""), o["available"].as<int64_t>(), o["total"].as<int64_t>()});
  return true;
}

template <class Input> bool encode(Input& in, int& count, int& percent) {
  JsonDocument d;
  if (!parse(in, d, R"({"runningItems":[{"id":true,"percent":true}]})")
      || !d["runningItems"].is<JsonArray>()) return false;
  JsonArray a = d["runningItems"];
  count = a.size();
  percent = -1;
  if (count && a[0]["percent"].is<float>()) {
    float p = a[0]["percent"];
    constexpr float WHOLE = 1.0f, FULL = 100;  // 割合と百分率の両方に対応
    if (p <= WHOLE) p *= FULL;
    percent = (int)p;
  }
  return true;
}

inline TunerUser tunerUser(JsonObject o) {
  static const std::string INTERNAL_PREFIX = "Mirakurun:";
  TunerUser u;
  const std::string id = o["id"] | "";
  JsonObject setting = o["streamSetting"];
  JsonObject channel = setting["channel"];
  u.priority = o["priority"] | 0;
  u.internal = id.compare(0, INTERNAL_PREFIX.size(), INTERNAL_PREFIX) == 0;
  u.program = !setting["eventId"].isNull();
  u.networkId = setting["networkId"].as<int64_t>();
  u.serviceId = setting["serviceId"].as<int64_t>();
  u.type = channel["type"] | "";
  u.channel = channel["channel"] | "";
  u.channelName = text::normalize(channel["name"] | "");
  for (JsonPair pid : o["streamInfo"].as<JsonObject>()) u.drops += pid.value()["drop"].as<int64_t>();
  return u;
}

template <class Input> bool tuners(Input& in, std::vector<Tuner>& out) {
  JsonDocument d;
  if (!parse(in, d, R"([{"name":true,"types":true,"isUsing":true,"isFault":true,"users":[{"id":true,"priority":true,
      "streamInfo":{"*":{"drop":true}},"streamSetting":
      {"networkId":true,"serviceId":true,"eventId":true,"channel":{"type":true,"channel":true,"name":true}}}]}])")
      || !d.is<JsonArray>()) return false;
  out.clear();
  for (JsonObject o : d.as<JsonArray>()) {
    Tuner t;
    t.busy = o["isUsing"] | false;
    t.fault = o["isFault"] | false;
    t.name = text::normalize(o["name"] | "");
    for (JsonVariant type : o["types"].as<JsonArray>()) {
      if (!t.types.empty()) t.types += " ";
      t.types += type | "";
    }
    for (JsonObject u : o["users"].as<JsonArray>()) t.users.push_back(tunerUser(u));
    out.push_back(t);
  }
  return true;
}

// 放送中の番組 (全チャンネル)
template <class Input> bool broadcasting(Input& in, const Channels& ch, Schedule& out) {
  JsonDocument d;
  if (!parse(in, d, R"([{"programs":[{"name":true,"startAt":true,"endAt":true,"channelId":true}]}])")
      || !d.is<JsonArray>()) return false;
  Schedule m;
  for (JsonObject o : d.as<JsonArray>()) {
    JsonObject first = o["programs"][0];
    if (first.isNull()) continue;
    const Program p = program(first, ch);
    m[p.channelId] = p;
  }
  out.swap(m);
  return true;
}

inline bool isRecordingUser(const TunerUser& u, int64_t id, const std::vector<Program>& recs) {
  if (u.program) return true;
  // 時刻指定予約の録画は視聴と同じ接続。優先度 (EPGStationの既定: 視聴0、録画1以上) で判別
  if (u.priority <= 0) return false;
  return std::any_of(recs.begin(), recs.end(), [id](const Program& r) { return r.channelId == id; });
}

// 音声とデータ放送のサービス。種別が不明なら映像扱い
inline bool hasVideo(const Channel& c) {
  constexpr int AUDIO = 0x02, TEMPORARY_AUDIO = 0xA2, TEMPORARY_DATA = 0xA3, DATA = 0xC0;
  return c.serviceType != AUDIO && c.serviceType != TEMPORARY_AUDIO && c.serviceType != TEMPORARY_DATA
      && c.serviceType != DATA;
}

// 利用者が見ているチャンネルのID。特定できなければ0
inline int64_t watchedChannel(const TunerUser& u, const Channels& ch) {
  if (u.serviceId) return u.networkId * NETWORK_ID_UNIT + u.serviceId;
  // チャンネル単位の接続: 名前が同じ局を優先。なければ主サービス (最小のID)
  int64_t first = 0;
  int count = 0;
  for (const auto& c : ch) {
    if (c.second.type != u.type || c.second.channel != u.channel || !hasVideo(c.second)) continue;
    if (!u.channelName.empty() && c.second.name == u.channelName) return c.first;
    if (!count) first = c.first;
    ++count;
  }
  // CSは1つのチャンネルに別々の局が並ぶため、候補が複数なら不明
  if (count == 1 || u.type == "GR" || u.type == "BS") return first;
  return 0;
}

// 利用者のチャンネル。局が不明ならMirakurunでの名前
inline Program userChannel(const TunerUser& u, const Channels& ch) {
  Program p;
  p.channelId = watchedChannel(u, ch);
  p.ch = u.type;
  p.station = u.channelName;
  const auto it = ch.find(p.channelId);
  if (it != ch.end()) { p.ch = it->second.label; p.station = it->second.name; }
  return p;
}

// チューナーごとの用途、局名、ドロップ数の集計。録画、視聴、EPG取得の順に優先
inline void describeTuners(std::vector<Tuner>& tuners, const std::vector<Program>& recs, const Channels& ch) {
  enum { UNUSED, EPG, WATCH, RECORD };
  static const char* const NAMES[] = {"", "EPG取得", "視聴", "録画"};
  for (Tuner& t : tuners) {
    int best = UNUSED;
    t.drops = 0;
    for (const TunerUser& u : t.users) {
      const Program p = userChannel(u, ch);
      int kind = WATCH;
      if (u.internal || u.priority < 0) kind = EPG;
      else if (isRecordingUser(u, p.channelId, recs)) kind = RECORD;
      t.drops = std::max(t.drops, u.drops);
      if (kind <= best) continue;
      best = kind;
      t.station = p.station;
    }
    t.use = NAMES[best];
  }
}

// 1種類分の放送中の一覧。チャンネル番号の順。同じ番組のサブチャンネルは省略
inline std::vector<Program> onAirList(const Schedule& schedule, const Channels& ch, const char* type) {
  constexpr size_t MAX_ITEMS = 80;
  struct Item { const Channel* channel; const Program* program; };
  std::vector<Item> items;
  for (const auto& entry : schedule) {
    const auto it = ch.find(entry.first);
    if (it == ch.end() || it->second.type != type || !hasVideo(it->second)) continue;
    items.push_back({&it->second, &entry.second});
  }
  std::stable_sort(items.begin(), items.end(),
                   [](const Item& a, const Item& b) { return a.channel->number < b.channel->number; });
  std::vector<Program> out;
  const Channel* last = nullptr;
  for (const Item& item : items) {
    const Program& p = *item.program;
    const bool same = last && last->channel == item.channel->channel && out.back().name == p.name &&
                      out.back().start == p.start;
    if (same) continue;
    if (out.size() >= MAX_ITEMS) break;
    out.push_back(p);
    last = item.channel;
  }
  return out;
}

inline OnAir onAir(const Schedule& schedule, const Channels& ch) {
  static constexpr const char* TYPES[BAND_COUNT] = {"GR", "BS", "CS"};
  OnAir out;
  for (int i = 0; i < BAND_COUNT; ++i) out[i] = onAirList(schedule, ch, TYPES[i]);
  return out;
}

// チューナーの利用者から視聴中のチャンネルを選択。同じチャンネルは1つに集約
inline std::vector<Program> watching(const std::vector<Tuner>& tuners, const std::vector<Program>& recs,
                                     const Channels& ch) {
  std::vector<Program> out;
  for (const Tuner& t : tuners) for (const TunerUser& u : t.users) {
    if (u.internal || u.priority < 0) continue;
    const Program p = userChannel(u, ch);
    if (isRecordingUser(u, p.channelId, recs)) continue;
    const bool known = std::any_of(out.begin(), out.end(), [&p](const Program& o) {
      return o.channelId == p.channelId && o.ch == p.ch && o.station == p.station;
    });
    if (!known) out.push_back(p);
  }
  return out;
}

// 視聴中のチャンネルへの番組情報の反映
inline void fillPrograms(std::vector<Program>& watches, const Schedule& schedule) {
  for (Program& w : watches) {
    const auto it = schedule.find(w.channelId);
    if (it == schedule.end()) continue;
    w.name = it->second.name;
    w.start = it->second.start;
    w.end = it->second.end;
  }
}
}  // namespace api
