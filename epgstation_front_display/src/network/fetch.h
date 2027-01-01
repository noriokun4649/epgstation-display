#pragma once
// EPGStationとMirakurunからの取得 (Core 0)
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <atomic>
#include "../device/log.h"
#include "../model/shared.h"
#include "../service/api.h"
#include "clock.h"
#include "logos.h"

inline int lastResponse = 0;  // 最後のHTTPの応答。負の値は応答なし

template <class F> bool get(const std::string& base, const std::string& path, F handler) {
  HTTPClient http;
  http.useHTTP10(true);  // chunked転送を避け、ストリームから直接JSONを取得
  constexpr int CONNECT_MS = 3000, READ_MS = 8000;
  http.setConnectTimeout(CONNECT_MS);
  http.setTimeout(READ_MS);
  if (!http.begin((base + path).c_str())) return false;
  const char* headers[] = {"Date"};
  http.collectHeaders(headers, sizeof headers / sizeof headers[0]);
  int code = http.GET();
  lastResponse = code;
  if (code > 0) adoptServerTime(http.header("Date"));
  bool ok = code == HTTP_CODE_OK && handler(http.getStream());
  LOG("[api] ok=%d %s%s (HTTP %d)\n", ok, base.c_str(), path.c_str(), code);
  http.end();
  return ok;
}

// 視聴中の番組情報と放送中の一覧。表示の開始、視聴チャンネルの変化、番組の終了、一定時間の経過で再取得
inline void updateWatches(State& s, const api::Channels& ch, api::Schedule& schedule) {
  constexpr uint32_t REFRESH_MS = 30000;
  static std::vector<int64_t> lastIds;
  static uint32_t lastFetch = 0;
  static bool lastWant = false;

  s.watches = api::watching(s.tuners, s.recs, ch);
  api::fillPrograms(s.watches, schedule);
  std::vector<int64_t> ids;
  bool ended = false;
  for (const Program& w : s.watches) {
    if (!w.channelId) continue;
    ids.push_back(w.channelId);
    if (w.end && timeOk() && w.end <= time(nullptr)) ended = true;
  }
  const bool want = wantOnAir;
  const bool changed = ids != lastIds || (want && !lastWant);
  lastIds = ids;
  lastWant = want;
  if ((ids.empty() && !want) || !s.epgOk) return;
  if (!changed && !ended && millis() - lastFetch < REFRESH_MS) return;
  lastFetch = millis();
  if (get(cfg.epg, "/api/schedules/broadcasting?isHalfWidth=true",
          [&](Stream& in) { return api::broadcasting(in, ch, schedule); })) {
    s.watches = api::watching(s.tuners, s.recs, ch);
    api::fillPrograms(s.watches, schedule);
    s.onAir = OnAir();
    if (want) s.onAir = api::onAir(schedule, ch);
  }
}

// Wi-Fiの切断理由の記録。自分からの切断は対象外
inline std::atomic<uint8_t> wifiReason{0};
inline void watchWifi() {
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
    const uint8_t reason = info.wifi_sta_disconnected.reason;
    if (reason != WIFI_REASON_ASSOC_LEAVE) wifiReason = reason;
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
}
inline std::string wifiError() {
  const uint8_t reason = wifiReason;
  if (!reason) return "";
  return WiFi.disconnectReasonName((wifi_err_reason_t)reason);
}

// 設定の接続先への接続の開始
inline uint32_t wifiTriedAt = 0;
inline void beginWifi() {
  const char* pass = nullptr;
  if (!cfg.pass.empty()) pass = cfg.pass.c_str();
  WiFi.begin(cfg.ssid.c_str(), pass);
  wifiTriedAt = millis();
}

// 切断が続くときの再接続。自動再接続の対象外の切断理由と、IPアドレスの取得待ちでの停止への対策
inline void retryWifi() {
  constexpr uint32_t RETRY_MS = 20000, SETTLE_MS = 100;
  if (millis() - wifiTriedAt < RETRY_MS) return;
  WiFi.disconnect();
  vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));  // 切断の完了待ち
  beginWifi();
  LOG("[wifi] retry\n");
}

inline void netTask(void*) {
  constexpr int64_t GB = 1000000000LL;
  constexpr uint32_t CHANNELS_MS = 6 * 3600 * 1000UL, SLOW_MS = 30000, FAST_MS = 5000, CONNECTING_MS = 500;
  constexpr uint32_t UPDATING_MS = 100, OFFLINE_MS = 10000;  // OFFLINE_MSより短い切断は、表示の変更なし
  constexpr uint32_t LOST_MS = 180000;  // 切断がこれより長ければ、すぐには戻らないと判断。再接続は継続
  constexpr int RECORDING_ITEMS = 8, LIST_ITEMS = 12;  // 取得する件数
  const std::string recordingLimit = "&limit=" + std::to_string(RECORDING_ITEMS);
  const std::string listLimit = "&limit=" + std::to_string(LIST_ITEMS);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  watchWifi();
  if (!cfg.dhcp) {
    IPAddress ip, gw, mask, dns;
    if (ip.fromString(cfg.ip.c_str()) && gw.fromString(cfg.gateway.c_str()) &&
        mask.fromString(cfg.mask.c_str()) && dns.fromString(cfg.dns.c_str()))
      WiFi.config(ip, gw, mask, dns);
  }
  beginWifi();

  State s;
  s.diskWarnBytes = (int64_t)cfg.diskWarnGB * GB;
  s.link.ssid = cfg.ssid;
  s.link.epgHost = cfg.epg.substr(cfg.epg.find_last_of('/') + 1);
  api::Channels ch;
  api::Schedule schedule;
  LogoStore logos;
  uint32_t lastSlow = 0, lastCh = 0, onlineAt = 0, wifiAt = 0;
  bool slowDone = false, timeReady = false;
  const auto publish = [&s] {
    xSemaphoreTake(lock_, portMAX_DELAY);
    shared = s;
    ++sharedVersion;
    xSemaphoreGive(lock_);
  };

  for (;;) {
    while (updating) vTaskDelay(pdMS_TO_TICKS(UPDATING_MS));
    s.wifi = WiFi.status() == WL_CONNECTED;
    s.link.wifiError = wifiError();
    if (!s.wifi) {
      s.epgOk = false;
      retryWifi();
    } else {
      wifiTriedAt = millis();
      s.rssi = WiFi.RSSI();
      s.link.wifiChannel = WiFi.channel();
      s.link.ip = WiFi.localIP().toString().c_str();
      s.link.gateway = WiFi.gatewayIP().toString().c_str();
      s.link.mask = WiFi.subnetMask().toString().c_str();
      s.link.dns = WiFi.dnsIP().toString().c_str();
      const IPAddress secondDns = WiFi.dnsIP(1);
      if (secondDns != IPAddress()) s.link.dns += std::string(", ") + secondDns.toString().c_str();
      if (!timeReady) {
        publish();  // 起動中の進み具合をすぐ表示
        startClock();
      }
      if (ch.empty() || millis() - lastCh > CHANNELS_MS) {
        if (get(cfg.epg, "/api/channels", [&](Stream& in) { return api::channels(in, ch); }))
          lastCh = millis();
      }
      if (!timeReady) timeReady = prepareTime();
      s.timeReady = timeReady;
      s.link.channels = ch.size();
      s.link.clockSource = clockSource.load();
      if (!s.loaded && s.link.epgVersion.empty())
        get(cfg.epg, "/api/version", [&](Stream& in) { return api::version(in, s.link.epgVersion); });
      if (!s.loaded && s.link.mirakurunVersion.empty() && !cfg.mirakurun.empty())
        get(cfg.mirakurun, "/api/status", [&](Stream& in) { return api::version(in, s.link.mirakurunVersion); });
      // 5秒ごと: 録画中の番組とチューナー
      s.chipTemp = (int)temperatureRead();
      const size_t lastRecs = s.recs.size();
      s.epgOk = get(cfg.epg, "/api/recording?isHalfWidth=true" + recordingLimit,
                    [&](Stream& in) { return api::recording(in, ch, s.recs); });
      s.link.epgCode = lastResponse;
      if (!cfg.mirakurun.empty() &&
          !get(cfg.mirakurun, "/api/tuners", [&](Stream& in) { return api::tuners(in, s.tuners); }))
        s.tuners.clear();
      api::describeTuners(s.tuners, s.recs, ch);
      updateWatches(s, ch, schedule);
      if (s.recs.size() < lastRecs) slowDone = false;  // 録画済みの一覧をすぐ更新
      // 30秒ごと: 予約・容量・エンコード・録画済み
      if (s.epgOk && (!slowDone || millis() - lastSlow > SLOW_MS)) {
        bool r = get(cfg.epg, "/api/reserves?type=normal&isHalfWidth=true" + listLimit,
                     [&](Stream& in) { return api::reserves(in, ch, time(nullptr), s.reserves); });
        get(cfg.epg, "/api/reserves/cnts", [&](Stream& in) { return api::conflicts(in, s.conflicts); });
        get(cfg.epg, "/api/storages", [&](Stream& in) { return api::storages(in, s.disks); });
        get(cfg.epg, "/api/encode?isHalfWidth=true",
            [&](Stream& in) { return api::encode(in, s.encoding, s.encodePercent); });
        get(cfg.epg, "/api/recorded?isHalfWidth=true&offset=0" + listLimit,
            [&](Stream& in) { return api::recorded(in, ch, s.recorded); });
        lastSlow = millis();
        slowDone = r;
      }
      if (s.epgOk && timeReady) s.loaded = true;
    }
    if (s.epgOk) onlineAt = millis();
    if (s.wifi) wifiAt = millis();
    s.offline = s.loaded && millis() - onlineAt > OFFLINE_MS;
    s.epgLost = millis() - onlineAt > LOST_MS;
    s.wifiLost = millis() - wifiAt > LOST_MS;
    // 開始時刻を過ぎた予約は次の取得を待たずに削除
    if (timeOk())
      while (!s.reserves.empty() && s.reserves[0].start <= time(nullptr)) s.reserves.erase(s.reserves.begin());

    const auto programs = [&s](auto use) {
      for (auto* list : {&s.recs, &s.watches, &s.reserves}) for (Program& p : *list) use(p);
      for (auto& list : s.onAir) for (Program& p : list) use(p);
      for (Recorded& r : s.recorded) use(r.program);
    };
    bool complete = true;
    programs([&](Program& p) { complete &= logos.applyKnown(p); });
    publish();
    if (s.epgOk && !complete) {  // 番組の表示を待たせないよう、足りないロゴは後から取得
      programs([&](Program& p) { if (!updating) p.logo = logos.get(p.channelId); });
      publish();
    }
    uint32_t waitMs = FAST_MS;
    if (!s.wifi || !timeReady) waitMs = CONNECTING_MS;
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(waitMs));  // 一覧を開いたときは待たずに再開
  }
}
