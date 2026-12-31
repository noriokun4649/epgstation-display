#pragma once
// Wi-Fi経由の書き込み。
//   GET  /info    版の識別値と、1回だけ使える乱数 (nonce)
//   POST /update  本体プログラム。X-Digest: 中身のSHA-256、X-Auth: HMAC-SHA256(鍵, nonce + X-Digest)
// 鍵は本体で生成し、USBのシリアルで "ota-pair" を受けたときだけ送信
#include <Arduino.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_app_desc.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <mbedtls/md.h>
#include <functional>
#include "../device/board.h"
#include "../model/stamp.h"
#include "portal.h"
#include "../model/version.h"

// 新しい版の確定を、起動直後ではなくWi-Fi接続後まで延期 (Arduinoコアの既定動作の置き換え)
extern "C" bool verifyRollbackLater() { return true; }

namespace ota {
constexpr const char* HOST = "epgstation-display";

inline std::string hex(const uint8_t* data, size_t size) {
  constexpr int HALF_BYTE = 4, LOW_BITS = 0x0F;
  static const char DIGITS[] = "0123456789abcdef";
  std::string o;
  for (size_t i = 0; i < size; ++i) { o += DIGITS[data[i] >> HALF_BYTE]; o += DIGITS[data[i] & LOW_BITS]; }
  return o;
}

inline std::string randomHex() {
  constexpr size_t BYTES = 16;
  uint8_t b[BYTES];
  esp_fill_random(b, sizeof b);
  return hex(b, sizeof b);
}

// 比較にかかる時間から値を推測されないよう、最後まで比較
inline bool same(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  uint8_t diff = 0;
  for (size_t i = 0; i < a.size(); ++i) diff |= a[i] ^ b[i];
  return diff == 0;
}

inline bool pending() {
  esp_ota_img_states_t state;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
         state == ESP_OTA_IMG_PENDING_VERIFY;
}

// 今の版の確定。確定前の再起動で前の版に復帰
inline void confirm() {
  if (pending()) esp_ota_mark_app_valid_cancel_rollback();
}

// ビルドごとに変わる識別子
inline std::string buildId(const esp_app_desc_t& app) { return hex(app.app_elf_sha256, sizeof app.app_elf_sha256); }
inline std::string buildId() { return buildId(*esp_app_get_description()); }
// 書き込みの段階。DOWNLOADINGとWRITINGは、割合 (0〜1) を渡して繰り返し通知。DOWNLOADINGはインターネット経由だけ
enum Stage { AUTHORIZED, DOWNLOADING, WRITING, VERIFIED };
using Progress = std::function<void(Stage, float)>;
// 書き込みの結果。okは成功したかどうか
using Result = std::function<void(bool ok, const std::string& title, const std::string& body)>;
// 表示用のバージョン。末尾は識別子の先頭
inline std::string versionLabel() {
  constexpr int ID_LENGTH = 6;
  return std::string("v") + APP_VERSION + " (" + buildId().substr(0, ID_LENGTH) + ")";
}

// 再起動後に結果を出すための記録
inline void remember() {
  esp_app_desc_t app;
  if (esp_ota_get_partition_description(esp_ota_get_boot_partition(), &app) != ESP_OK) return;
  store::saveText("otanew", buildId(app));
  store::saveText("otaold", buildId());
  store::saveText("otalabel", versionLabel());
}

class Updater {
  static constexpr size_t SHA_BYTES = 32;
  static constexpr uint32_t RESTART_MS = 1000;
  static constexpr uint32_t CONFIRM_MS = 10000;

  WebServer& web_;
  std::string key_, nonce_, digest_, error_;
  mbedtls_md_context_t sha_;
  bool enabled_ = false, started_ = false, writing_ = false, done_ = false;
  uint32_t shownAt_ = 0;  // 進み具合を最後に通知した時刻
  uint32_t doneAt_ = 0, startedAt_ = 0;
  std::string line_;
  Progress progress_;
  Result result_;
  std::string expected_, from_, fromLabel_;  // 前回の書き込みの記録: 新しい版、前の版、前の版の表示名

  std::string sign(const std::string& text) const {
    uint8_t out[SHA_BYTES];
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), (const uint8_t*)key_.data(), key_.size(),
                    (const uint8_t*)text.data(), text.size(), out);
    return hex(out, sizeof out);
  }

  // uptimeは稼働時間 (秒)、resetは直前の再起動の理由 (esp_reset_reason_t)
  void info() {
    constexpr uint32_t MS_PER_SEC = 1000;
    nonce_ = randomHex();
    std::string body = "{\"app\":\"" + std::string(HOST) + "\",\"version\":\"" +
                       buildId() + "\",\"confirmed\":";
    if (pending()) body += "false"; else body += "true";
    body += ",\"board\":\"" + std::string(board::NAME) + "\",\"label\":\"" + versionLabel() + "\",\"uptime\":" + std::to_string(millis() / MS_PER_SEC) +
            ",\"reset\":" + std::to_string(esp_reset_reason()) + ",\"heap\":" + std::to_string(ESP.getFreeHeap()) + ",\"nonce\":\"" + nonce_ + "\"}";
    web_.send(HTTP_CODE_OK, "application/json", body.c_str());
  }

  void stop(const char* title, const std::string& message) {
    if (writing_) Update.abort();
    WiFi.setSleep(true);
    writing_ = false;
    if (!error_.empty()) return;  // 結果は1回の書き込みにつき1つ
    error_ = message;
    Serial.printf("[ota] %s: %s\n", title, message.c_str());
    result_(false, title, message + "。現在のバージョン: " + versionLabel());
  }
  void fail(const std::string& message) { stop("アップデート失敗", message); }
  void reject(const std::string& message) { stop("アップデートを拒否しました", message); }

  void recall() {
    expected_ = store::loadText("otanew");
    from_ = store::loadText("otaold");
    fromLabel_ = store::loadText("otalabel");
  }
  // 新しい版は確定後に成功扱い
  void report() {
    if (expected_.empty()) return;
    const std::string now = buildId();
    if (now == expected_) {
      if (pending()) return;
      result_(true, "アップデート完了", fromLabel_ + " → " + versionLabel());
    } else if (now == from_) {
      result_(false, "アップデート失敗", "起動できなかったため、" + versionLabel() + " に戻しました");
    }
    expected_.clear();
    for (const char* name : {"otanew", "otaold", "otalabel"}) store::saveText(name, "");
  }

  void begin() {
    error_.clear();
    writing_ = false;
    digest_ = web_.header("X-Digest").c_str();
    const std::string nonce = nonce_, auth = web_.header("X-Auth").c_str();
    nonce_.clear();  // 使い回しの防止
    if (!enabled_) { reject("Wi-Fi経由のアップデートは、設定でオフになっています"); return; }
    if (auth.empty()) { reject("鍵がありません"); return; }
    if (nonce.empty()) { reject("認証の期限が切れています"); return; }
    if (!same(sign(nonce + digest_), auth)) { reject("鍵が違います"); return; }
    if (!Update.begin(web_.clientContentLength())) { fail(Update.errorString()); return; }
    writing_ = true;
    mbedtls_md_starts(&sha_);
    WiFi.setSleep(false);
    progress_(AUTHORIZED, 0);
  }

  void write(HTTPRaw& raw) {
    if (!writing_) return;
    mbedtls_md_update(&sha_, raw.buf, raw.currentSize);
    if (Update.write(raw.buf, raw.currentSize) != raw.currentSize) { fail(Update.errorString()); return; }
    constexpr uint32_t SHOW_MS = 100;  // 描画で受信を遅らせないための間隔
    if (millis() - shownAt_ < SHOW_MS) return;
    progress_(WRITING, (float)raw.totalSize / web_.clientContentLength());
    shownAt_ = millis();
  }

  void end() {
    if (!writing_) return;
    uint8_t out[SHA_BYTES];
    mbedtls_md_finish(&sha_, out);
    if (!same(hex(out, sizeof out), digest_)) { fail("ファイルが破損しています"); return; }
    if (!Update.end()) { fail(Update.errorString()); return; }
    writing_ = false;
    remember();
    done_ = true;
    progress_(VERIFIED, 1);
  }

  void receive() {
    HTTPRaw& raw = web_.raw();
    if (raw.status == RAW_START) begin();
    else if (raw.status == RAW_WRITE) write(raw);
    else if (raw.status == RAW_END) end();
    else fail("通信が切れました");
  }

  void reply() {
    if (!done_) {
      if (error_.empty()) error_ = "データがありません";
      web_.send(HTTP_CODE_FORBIDDEN, "text/plain; charset=utf-8", error_.c_str());
      return;
    }
    web_.send(HTTP_CODE_OK, "text/plain", "OK");
    doneAt_ = millis();
  }

  void readSerial() {
    constexpr size_t MAX_LINE = 32;
    while (Serial.available()) {
      const char c = Serial.read();
      if (c != '\n') { if (line_.size() < MAX_LINE) line_ += c; continue; }
      if (line_ == "ota-pair") {
        if (started_ && enabled_) Serial.printf("[ota] pair %s %s\n", WiFi.localIP().toString().c_str(), key_.c_str());
        else Serial.println("[ota] unavailable");
      }
      line_.clear();
    }
  }

 public:
  Updater(WebServer& web, Progress progress, Result result)
      : web_(web), progress_(progress), result_(result) {}

  // 使用するヘッダー (X-Digest, X-Auth) の登録は呼び出し側の担当
  void start(bool enabled) {
    enabled_ = enabled;
    key_ = store::secret("otakey", randomHex());
    mbedtls_md_init(&sha_);
    mbedtls_md_setup(&sha_, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0);
    web_.on("/info", HTTP_GET, [this] { info(); });
    web_.on("/update", HTTP_POST, [this] { reply(); }, [this] { receive(); });
    recall();
    started_ = true;
  }

  bool busy() const { return writing_ || done_; }

  void loop() {
    readSerial();
    if (WiFi.status() == WL_CONNECTED) {
      if (!startedAt_) startedAt_ = stamp(millis());
      if (startedAt_ && millis() - startedAt_ > CONFIRM_MS) {
        static bool confirmed = false;
        if (!confirmed) confirm();
        confirmed = true;
      }
    }
    if (started_) report();
    if (done_ && doneAt_ && millis() - doneAt_ > RESTART_MS) ESP.restart();
  }
};
}  // namespace ota
