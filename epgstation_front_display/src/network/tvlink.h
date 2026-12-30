#pragma once
// TVTestとの通信 (Core 0)
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include "../model/shared.h"
#include "../model/stamp.h"
#include "../service/tvtest.h"

// 戻り値はHTTPの結果。応答を読めなければ0
template <class F> int tvCall(const std::string& path, const std::string& body, F handler) {
  constexpr int CONNECT_MS = 2000, READ_MS = 8000;
  HTTPClient http;
  http.useHTTP10(true);
  http.setConnectTimeout(CONNECT_MS);
  http.setTimeout(READ_MS);
  if (!http.begin(String(cfg.tvtest.c_str()) + path.c_str())) return 0;
  http.addHeader("X-Api-Token", cfg.tvToken.c_str());
  int code;
  if (body.empty()) {
    code = http.GET();
  } else {
    http.addHeader("Content-Type", "application/json");
    code = http.POST(String(body.c_str()));
  }
  if (code == HTTP_CODE_OK && !handler(http.getStream())) code = 0;
  http.end();
  return code;
}

// 局の一覧はBonDriverが変わったときだけ再取得
inline void updateTvChannels(TvState& tv) {
  constexpr uint32_t RETRY_MS = 30000;
  static std::string driver;
  static uint32_t triedAt = 0;
  if (!tv.ok || (tv.channels && driver == tv.driver)) return;
  if (triedAt && driver == tv.driver && millis() - triedAt < RETRY_MS) return;
  triedAt = stamp(millis());
  driver = tv.driver;
  tv.channels.reset();
  auto list = std::make_shared<std::vector<TvChannel>>();
  if (tvCall("/api/v1/channels", "", [&](Stream& in) { return tvtest::channels(in, *list); }) == HTTP_CODE_OK) tv.channels = list;
}

inline void tvTask(void*) {
  constexpr uint32_t POLL_MS = 3000, AFTER_COMMAND_MS = 1000, ERROR_MS = 6000;
  TvState tv;
  tv.enabled = true;
  uint32_t waitMs = POLL_MS, errorAt = 0;
  for (;;) {
    tvtest::Command c;
    const bool received = xQueueReceive(tvQueue, &c, pdMS_TO_TICKS(waitMs)) == pdTRUE;
    if (updating || WiFi.status() != WL_CONNECTED || (!received && !wantTv)) continue;
    std::string error;
    if (received && c.type != tvtest::REFRESH) {
      // 音量や選局は今の状態が必要なため、未取得なら先に取得
      if (!tv.ok) tv.ok = tvCall("/api/v1/status", "", [&](Stream& in) { return tvtest::status(in, tv); }) == HTTP_CODE_OK;
      updateTvChannels(tv);
      const tvtest::Request r = tvtest::request(c, tv);
      if (r.path.empty()) error = "現在のBonDriverにこの局がありません";
      else error = tvtest::error(tvCall(r.path, r.body, [](Stream&) { return true; }));
    }
    const int code = tvCall("/api/v1/status", "", [&](Stream& in) { return tvtest::status(in, tv); });
    tv.ok = code == HTTP_CODE_OK;
    if (!tv.ok) error = tvtest::error(code);
    updateTvChannels(tv);
    // 操作のエラーは一定時間だけ表示。通信のエラーは直り次第消去
    if (!error.empty() || !tv.ok || millis() - errorAt > ERROR_MS) {
      tv.error = error;
      errorAt = millis();
      if (!tv.ok) errorAt -= ERROR_MS + 1;
    }
    waitMs = POLL_MS;
    if (received) waitMs = AFTER_COMMAND_MS;
    xSemaphoreTake(lock_, portMAX_DELAY);
    sharedTv = tv;
    ++tvVersion;
    xSemaphoreGive(lock_);
  }
}

inline void sendTv(const tvtest::Command& c) {
  if (tvQueue) xQueueSend(tvQueue, &c, 0);
}
