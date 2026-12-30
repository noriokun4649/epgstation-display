#pragma once
// インターネット上のファイルによるアップデート。確認とダウンロードは別のタスクで実行し、画面の動きを継続
#include <Arduino.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Update.h>
#include <WiFi.h>
#include <mbedtls/ecdsa.h>
#include <mbedtls/sha256.h>
#include <atomic>
#include <vector>
#include "../device/board.h"
#include "../model/release_key.h"
#include "../model/version.h"
#include "../service/release.h"
#include "ota.h"
#include "resolve.h"

class Downloader {
  static constexpr size_t SHA_BYTES = 32, NUMBER_BYTES = 32, POINT_BYTES = 65;
  enum Job { NONE, CHECK, INSTALL };

  SemaphoreHandle_t lock_ = xSemaphoreCreateMutex();
  Release release_;                  // lock_で保護
  std::string url_;                  // タスクの停止中だけ変更
  std::string error_;                // タスクの終了後だけ参照
  std::atomic<int> job_{NONE};
  std::atomic<bool> finished_{false};
  std::atomic<uint32_t> version_{1};
  std::atomic<int> received_{0};
  int total_ = 0;
  uint32_t checkedAt_ = 0, waitMs_ = FIRST_MS;
  static constexpr uint32_t FIRST_MS = 60000, RETRY_MS = 3600000, DAY_MS = 86400000;

  template <class F> void change(F edit) {
    xSemaphoreTake(lock_, portMAX_DELAY);
    edit(release_);
    xSemaphoreGive(lock_);
    ++version_;
  }

  static std::vector<uint8_t> bytes(const std::string& hex) {
    constexpr int DIGITS = 2, RADIX = 16;
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 1 < hex.size(); i += DIGITS)
      out.push_back(strtoul(hex.substr(i, DIGITS).c_str(), nullptr, RADIX));
    return out;
  }

  static bool verify(const Release& r) {
    const std::string text = release::signedText(r, board::NAME);
    const std::vector<uint8_t> key = bytes(RELEASE_PUBLIC_KEY), signature = bytes(r.signature);
    if (key.size() != POINT_BYTES || signature.size() != NUMBER_BYTES * 2) return false;
    uint8_t hash[SHA_BYTES];
    mbedtls_ecp_group group;
    mbedtls_ecp_point point;
    mbedtls_mpi a, b;
    mbedtls_ecp_group_init(&group);
    mbedtls_ecp_point_init(&point);
    mbedtls_mpi_init(&a);
    mbedtls_mpi_init(&b);
    const bool ok = mbedtls_sha256((const uint8_t*)text.data(), text.size(), hash, 0) == 0 &&
                    mbedtls_ecp_group_load(&group, MBEDTLS_ECP_DP_SECP256R1) == 0 &&
                    mbedtls_ecp_point_read_binary(&group, &point, key.data(), key.size()) == 0 &&
                    mbedtls_ecp_check_pubkey(&group, &point) == 0 &&
                    mbedtls_mpi_read_binary(&a, signature.data(), NUMBER_BYTES) == 0 &&
                    mbedtls_mpi_read_binary(&b, signature.data() + NUMBER_BYTES, NUMBER_BYTES) == 0 &&
                    mbedtls_ecdsa_verify(&group, hash, sizeof hash, &point, &a, &b) == 0;
    mbedtls_mpi_free(&b);
    mbedtls_mpi_free(&a);
    mbedtls_ecp_point_free(&point);
    mbedtls_ecp_group_free(&group);
    return ok;
  }

  // 接続してhandlerに渡す処理。戻り値はエラー文 (空なら成功)
  template <class F> static std::string open(const std::string& url, F handler) {
    constexpr int CONNECT_MS = 10000, READ_MS = 15000, HANDSHAKE_SEC = 20;
    IPAddress address;
    if (!resolve(release::hostOf(url).c_str(), address)) return "DNSエラーのため、サーバーを見つけられません";
    NetworkClientSecure secure;
    HTTPClient http;
    http.useHTTP10(true);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);  // 配布サービスの保存先への転送用
    http.setConnectTimeout(CONNECT_MS);
    http.setTimeout(READ_MS);
    bool ready;
    if (url.rfind("https://", 0) == 0) {
      secure.useBuiltinCACertBundle();
      secure.setHandshakeTimeout(HANDSHAKE_SEC);
      ready = http.begin(secure, url.c_str());
    } else {
      ready = http.begin(url.c_str());
    }
    if (!ready) return "アップデートのURLが正しくありません";
    const int code = http.GET();
    std::string error;
    if (code == HTTP_CODE_OK) error = handler(http);
    else if (code > 0) error = "サーバーエラー (HTTP " + std::to_string(code) + ")";
    else error = "サーバーに接続できません";
    Serial.printf("[release] HTTP %d, heap %u\n", code, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    http.end();
    return error;
  }

  std::string check() {
    Release r;
    std::string error = open(url_, [&r](HTTPClient& http) { return release::parse(http.getStream(), board::NAME, r); });
    if (error.empty() && !verify(r)) error = "署名を検証できません";
    change([&](Release& now) {
      now = r;
      now.error = error;
      now.checkedAt = time(nullptr);
      now.state = RELEASE_LATEST;
      if (!error.empty()) now.state = RELEASE_ERROR;
      else if (release::newer(r.version, APP_VERSION)) now.state = RELEASE_FOUND;
    });
    return error;
  }

  std::string receive(HTTPClient& http, const Release& r) {
    constexpr size_t CHUNK = 4096;
    if (http.getSize() >= 0 && http.getSize() != r.size) return "ファイルの大きさが違います";
    if (!Update.begin(r.size)) return Update.errorString();
    std::vector<uint8_t> buffer(CHUNK);
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    std::string error;
    while (received_ < r.size && error.empty()) {
      const size_t want = std::min<size_t>(CHUNK, r.size - received_);
      const size_t got = http.getStream().readBytes(buffer.data(), want);
      mbedtls_sha256_update(&sha, buffer.data(), got);
      if (!got) error = "通信が切れました";
      else if (Update.write(buffer.data(), got) != got) error = Update.errorString();
      received_ += got;
      vTaskDelay(1);  // 同じコアの他の処理への譲歩
    }
    uint8_t hash[SHA_BYTES];
    mbedtls_sha256_finish(&sha, hash);
    mbedtls_sha256_free(&sha);
    if (error.empty() && ota::hex(hash, sizeof hash) != r.digest) error = "ファイルが破損しています";
    if (!error.empty()) { Update.abort(); return error; }
    if (!Update.end()) return Update.errorString();
    ota::remember();
    return "";
  }

  std::string install() {
    if (ota::pending()) return "起動の確認が終わっていません。10秒ほど待ってからやり直してください";
    WiFi.setSleep(false);
    const Release r = release();
    const std::string error = open(release::fileUrl(url_, r.file), [&](HTTPClient& http) { return receive(http, r); });
    WiFi.setSleep(true);
    return error;
  }

  static void run(void* arg) {
    Downloader& d = *(Downloader*)arg;
    if (d.job_ == INSTALL) d.error_ = d.install(); else d.error_ = d.check();
    Serial.printf("[release] job %d: %s\n", (int)d.job_, d.error_.c_str());
    d.finished_ = true;
    vTaskDelete(nullptr);
  }

  bool start(Job job) {
    constexpr int STACK_BYTES = 12288;
    error_.clear();
    finished_ = false;
    job_ = job;
    if (xTaskCreatePinnedToCore(run, "release", STACK_BYTES, this, 1, nullptr, 0) == pdPASS) return true;
    job_ = NONE;
    return false;
  }

 public:
  Release release() {
    xSemaphoreTake(lock_, portMAX_DELAY);
    const Release r = release_;
    xSemaphoreGive(lock_);
    return r;
  }
  uint32_t version() const { return version_; }

  bool check(const std::string& url) {
    if (job_ != NONE || WiFi.status() != WL_CONNECTED) return false;
    url_ = url;
    if (!start(CHECK)) return false;
    change([](Release& r) { r.state = RELEASE_CHECKING; });
    return true;
  }

  // 通信を始められないときの、理由の表示
  void reject(const std::string& reason) {
    if (job_ != NONE) return;
    change([&](Release& r) { r = Release(); r.state = RELEASE_ERROR; r.error = reason; });
  }

  // 確認で見つかった版の書き込みの開始
  bool startInstall() {
    const Release r = release();
    if (job_ != NONE || r.state != RELEASE_FOUND) return false;
    received_ = 0;
    total_ = r.size;
    return start(INSTALL);
  }
  bool installing() const { return job_ == INSTALL; }
  float progress() const { return (float)received_ / std::max(total_, 1); }
  // 書き込みが終わったときだけtrue。errorが空なら成功
  bool finishInstall(std::string& error) {
    if (!installing() || !finished_) return false;
    error = error_;
    job_ = NONE;
    return true;
  }

  // 1日1回の自動の確認。新しい版を見つけたときだけtrue (手動の確認でも同じ)
  bool loop(const std::string& url, bool automatic) {
    if (job_ == CHECK && finished_) {
      waitMs_ = DAY_MS;
      if (!error_.empty()) waitMs_ = RETRY_MS;
      checkedAt_ = millis();
      job_ = NONE;
      return release().state == RELEASE_FOUND;
    }
    if (automatic && millis() - checkedAt_ > waitMs_ && !check(url)) {
      checkedAt_ = millis();  // 未接続なら、間隔を置いて再試行
      waitMs_ = FIRST_MS;
    }
    return false;
  }
};
