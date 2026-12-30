#pragma once
// TVTestの操作 (TVTest-WebAPIプラグイン)。応答の変換と送信内容の組み立てのみ。通信方法には依存なし
#include <algorithm>
#include <string>
#include <vector>
#include "api.h"
#include "../model/state.h"

namespace tvtest {
enum Type { REFRESH, NEXT, PREV, VOLUME_UP, VOLUME_DOWN, MUTE, FULLSCREEN, CAPTION, TUNE, TYPE_COUNT };
struct Command { int type = REFRESH; int64_t channelId = 0; };  // channelIdはTUNE専用
struct Request { std::string path, body; };

template <class Input> bool status(Input& in, TvState& tv) {
  JsonDocument d;
  if (!api::parse(in, d, R"({"driver":true,"channel":{"name":true,"networkId":true,"serviceId":true},
      "service":{"name":true,"serviceId":true},"volume":true,"mute":true,"window":{"fullscreen":true},
      "caption":{"enabled":true}})") || !d["volume"].is<int>()) return false;
  JsonObject channel = d["channel"], service = d["service"];
  tv.driver = d["driver"] | "";
  tv.volume = d["volume"];
  tv.mute = d["mute"] | false;
  tv.fullscreen = d["window"]["fullscreen"] | false;
  tv.caption = d["caption"]["enabled"] | false;
  tv.name = text::normalize(channel["name"] | "");
  int64_t serviceId = channel["serviceId"].as<int64_t>();
  if (!service.isNull()) {  // チャンネル単位の選局では、実際に見ているサービスを優先
    tv.name = text::normalize(service["name"] | "");
    serviceId = service["serviceId"].as<int64_t>();
  }
  tv.channelId = 0;
  if (serviceId) tv.channelId = channel["networkId"].as<int64_t>() * api::NETWORK_ID_UNIT + serviceId;
  return true;
}

template <class Input> bool channels(Input& in, std::vector<TvChannel>& out) {
  JsonDocument d;
  if (!api::parse(in, d, R"({"spaces":[{"index":true,"name":true,"channels":[{"index":true,"name":true,
      "networkId":true,"serviceId":true,"disabled":true}]}]})") || !d["spaces"].is<JsonArray>()) return false;
  out.clear();
  for (JsonObject space : d["spaces"].as<JsonArray>()) for (JsonObject o : space["channels"].as<JsonArray>()) {
    if (o["disabled"] | false) continue;
    TvChannel c;
    c.space = space["index"] | 0;
    c.index = o["index"] | 0;
    c.serviceId = o["serviceId"] | 0;
    c.channelId = o["networkId"].as<int64_t>() * api::NETWORK_ID_UNIT + c.serviceId;
    c.name = text::normalize(o["name"] | "");
    c.group = text::normalize(space["name"] | "");
    out.push_back(c);
  }
  return true;
}

inline const char* boolText(bool v) {
  if (v) return "true";
  return "false";
}

// 送信内容。選局先が一覧になければpathは空
inline Request request(const Command& c, const TvState& tv) {
  constexpr int VOLUME_STEP = 5, MAX_VOLUME = 100;
  static const std::string BASE = "/api/v1/";
  if (c.type == NEXT) return {BASE + "channel", R"({"direction":"up"})"};
  if (c.type == PREV) return {BASE + "channel", R"({"direction":"down"})"};
  if (c.type == VOLUME_UP || c.type == VOLUME_DOWN) {
    int step = VOLUME_STEP;
    if (c.type == VOLUME_DOWN) step = -VOLUME_STEP;
    const int volume = std::min(std::max(tv.volume + step, 0), MAX_VOLUME);
    return {BASE + "volume", "{\"volume\":" + std::to_string(volume) + "}"};
  }
  if (c.type == MUTE) return {BASE + "mute", std::string("{\"mute\":") + boolText(!tv.mute) + "}"};
  if (c.type == FULLSCREEN) return {BASE + "window", std::string("{\"fullscreen\":") + boolText(!tv.fullscreen) + "}"};
  if (c.type == CAPTION) return {BASE + "caption", std::string("{\"enabled\":") + boolText(!tv.caption) + "}"};
  if (c.type != TUNE || !tv.channels) return {};
  for (const TvChannel& t : *tv.channels) {
    if (t.channelId != c.channelId) continue;
    return {BASE + "channel", "{\"space\":" + std::to_string(t.space) + ",\"channel\":" + std::to_string(t.index) +
                                  ",\"serviceId\":" + std::to_string(t.serviceId) + "}"};
  }
  return {};
}

// HTTPの結果に対応するエラー文。成功なら空
inline std::string error(int code) {
  constexpr int OK = 200, UNAUTHORIZED = 401, CONFLICT = 409, UNAVAILABLE = 503;
  if (code == OK) return "";
  if (code <= 0) return "TVTestに接続できません";
  if (code == UNAUTHORIZED) return "トークンが違います";
  if (code == CONFLICT) return "チャンネルを変えられません";
  if (code == UNAVAILABLE) return "TVTestが応答しません";
  return "操作できません (" + std::to_string(code) + ")";
}
}  // namespace tvtest
