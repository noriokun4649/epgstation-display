#pragma once
// アップデートの進行と結果の表示
#include <Arduino.h>
#include <WiFi.h>
#include "../network/download.h"
#include "../network/ota.h"
#include "../ui/ui.h"
#include "notices.h"
#include "screen.h"

inline Downloader downloader;

// アップデート中の表示
inline ui::UpdateState updateState;
inline void drawUpdating() {
  const uint32_t now = millis();
  seg14::glow.begin(now);
  ui::updating(canvas, updateState, now);
}

// 最初の表示。onlineはインターネット経由かどうか
inline void beginUpdating(const std::string& version, bool online) {
  constexpr uint32_t SLIDE_MS = 450;
  setFast(true);
  updating = true;
  lcd.setBrightness(cfg.brightness);
  updateState = ui::UpdateState();
  updateState.version = version;
  updateState.online = online;
  if (online) updateState.stage = ui::UPDATE_PREPARE;
  animate(SLIDE_MS, [](float p) { updateState.slide = p; drawUpdating(); });
  updateState.slide = 1;
}

// 段階と割合の反映。LAN経由の受信中はloop()が止まるため、段階が変わるたびに動きの最後まで描画
inline void showUpdating(ota::Stage stage, float progress) {
  constexpr uint32_t VERIFY_MS = 700, BOOT_MS = 500;
  ui::UpdateState& u = updateState;
  if (stage == ota::AUTHORIZED) {
    beginUpdating(ota::versionLabel(), false);
  } else if (stage == ota::DOWNLOADING) {
    u.received = progress;
  } else if (stage == ota::WRITING) {
    u.stage = ui::UPDATE_WRITE;
    if (u.online) u.received = 1;
    u.written = progress;
  } else {
    u.written = 1;
    u.stage = ui::UPDATE_VERIFY;
    animate(VERIFY_MS, [&](float p) { u.verified = p; drawUpdating(); });
    u.verified = 1;
    u.stage = ui::UPDATE_RESTART;
    animate(BOOT_MS, [](float) { drawUpdating(); });
  }
  drawUpdating();
  present();
}

// アップデート画面のボタン。新しい版があれば書き込み、なければ確認
inline void pressUpdate() {
  if (WiFi.status() != WL_CONNECTED) { downloader.reject("Wi-Fiに接続していません"); return; }
  const Release r = downloader.release();
  setFast(true);  // 暗号の計算の時間を短縮
  if (r.state != RELEASE_FOUND) { downloader.check(cfg.updateSource()); return; }
  beginUpdating(std::string("v") + APP_VERSION + " → v" + r.version, true);
  if (!downloader.startInstall()) updating = false;
}

// 書き込みの結果。受信中はloop()が止まるため、その場でも描画
inline void showResult(bool ok, const std::string& title, const std::string& body) {
  Notice n{title, body, !ok};
  n.keep = true;
  if (timeOk()) n.at = time(nullptr);
  notifier.add(n);
  lcd.setBrightness(cfg.brightness);
  ui::notice(canvas, n, 0);
  present();
}

// インターネット経由の書き込みの進行。書き込み中はtrue
inline bool serveInstall() {
  if (!downloader.installing()) return false;
  std::string error;
  if (!downloader.finishInstall(error)) {
    if (downloader.writing()) showUpdating(ota::WRITING, downloader.written());
    else showUpdating(ota::DOWNLOADING, downloader.received());
    return true;
  }
  if (error.empty()) {
    showUpdating(ota::VERIFIED, 1);
    ESP.restart();
  }
  showResult(false, "アップデート失敗", error + "。現在のバージョン: " + ota::versionLabel());
  return false;
}

// 新しい版の確認と、見つけたときのお知らせ。同じ版のお知らせは1回だけ
inline void checkRelease(bool onPage) {
  static std::string noticed;
  if (!downloader.loop(cfg.updateSource(), cfg.updateCheck)) return;
  const std::string version = downloader.release().version;
  if (version != noticed && !onPage) notify("アップデートがあります", "バージョン " + version);
  noticed = version;
}
