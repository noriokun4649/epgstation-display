#pragma once
// 時刻合わせ。録画サーバーの応答の時刻を先に使い、以後はNTPで補正
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <sys/time.h>
#include <atomic>
#include "../model/shared.h"
#include "../model/stamp.h"
#include "../service/httpdate.h"
#include "resolve.h"

constexpr const char* NTP_HOST = "ntp.nict.jp";

inline std::atomic<const char*> clockSource{"RTC"};  // 時刻の取得元。RTCは再起動前からの継続

// 時刻が未定のときだけ、HTTPの応答の時刻を使用。インターネットやDNSに依存なし
inline void adoptServerTime(const String& date) {
  if (timeOk()) return;
  timeval now = {};
  now.tv_sec = parseHttpDate(date.c_str());
  if (!now.tv_sec) return;
  settimeofday(&now, nullptr);
  clockSource = "EPGSTATION";
  Serial.println("[time] server");
}

// NTPサーバーへの問い合わせ
inline bool fetchTime() {
  constexpr int PACKET = 48, NTP_PORT = 123, LOCAL_PORT = 2390, MODE_MASK = 7, SERVER_MODE = 4;
  constexpr int STRATUM = 1, MAX_STRATUM = 15, ORIGIN = 24, TRANSMIT = 40, STAMP = 8;
  constexpr uint8_t CLIENT_REQUEST = 0x23;  // バージョン4、クライアント
  constexpr int STAMP_BYTES = 4, BYTE_BITS = 8;
  constexpr uint32_t POLL_MS = 5, REPLY_MS = 1000, NTP_TO_UNIX = 2208988800UL;
  constexpr int FRACTION = 4, FRACTION_BITS = 32;
  constexpr uint64_t USEC_PER_SEC = 1000000;
  IPAddress address;
  if (!resolve(NTP_HOST, address)) return false;
  WiFiUDP udp;
  uint8_t packet[PACKET] = {CLIENT_REQUEST}, nonce[STAMP];
  esp_fill_random(nonce, STAMP);  // 応答の照合用
  memcpy(packet + TRANSMIT, nonce, STAMP);
  if (!udp.begin(LOCAL_PORT) || !udp.beginPacket(address, NTP_PORT)) return false;
  udp.write(packet, PACKET);
  if (!udp.endPacket()) return false;
  const uint32_t sent = millis();
  while (millis() - sent < REPLY_MS) {
    if (udp.parsePacket() < PACKET) { delay(POLL_MS); continue; }
    if (udp.read(packet, PACKET) != PACKET || memcmp(packet + ORIGIN, nonce, STAMP) != 0) continue;
    if ((packet[0] & MODE_MASK) != SERVER_MODE || !packet[STRATUM] || packet[STRATUM] > MAX_STRATUM) return false;
    uint32_t seconds = 0, fraction = 0;
    for (int i = 0; i < STAMP_BYTES; ++i) {
      seconds = seconds << BYTE_BITS | packet[TRANSMIT + i];
      fraction = fraction << BYTE_BITS | packet[TRANSMIT + FRACTION + i];
    }
    timeval now = {};
    now.tv_sec = seconds - NTP_TO_UNIX;
    now.tv_usec = fraction * USEC_PER_SEC >> FRACTION_BITS;
    settimeofday(&now, nullptr);
    clockSource = "NTP";
    return true;
  }
  return false;
}

// NTPでの定期的な時刻合わせ。DNSの応答待ちでほかの取得を止めないよう、専用のタスクで実行
inline void clockTask(void*) {
  constexpr uint32_t INTERVAL_MS = 3600000, RETRY_MS = 60000, CONNECTING_MS = 500;
  for (;;) {
    uint32_t waitMs = CONNECTING_MS;
    if (WiFi.status() == WL_CONNECTED) {
      waitMs = RETRY_MS;
      const uint32_t start = millis();
      const bool ok = fetchTime();
      if (ok) waitMs = INTERVAL_MS;
      Serial.printf("[time] ok=%d %lums\n", ok, (unsigned long)(millis() - start));
    }
    vTaskDelay(pdMS_TO_TICKS(waitMs));
  }
}

// 時刻合わせの開始。接続後に1回だけ
inline uint32_t clockStartedAt = 0;
inline void startClock() {
  constexpr int STACK_BYTES = 4096;
  if (clockStartedAt) return;
  clockStartedAt = stamp(millis());
  setenv("TZ", "JST-9", 1);
  tzset();
  xTaskCreatePinnedToCore(clockTask, "clock", STACK_BYTES, nullptr, 1, nullptr, 0);
}

// 時刻が決まったか。合わないまま一定時間が過ぎたら、時刻なしで続行
inline bool prepareTime() {
  constexpr uint32_t GIVE_UP_MS = 15000;
  return timeOk() || millis() - clockStartedAt > GIVE_UP_MS;
}
