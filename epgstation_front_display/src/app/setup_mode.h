#pragma once
// 設定モードの進行
#include <Arduino.h>
#include "../network/portal.h"
#include "../ui/ui.h"
#include "boot.h"
#include "input.h"
#include "restart.h"
#include "screen.h"

constexpr uint32_t SETUP_SHOW_MS = 10;
[[noreturn]] inline void runSetup() {
  constexpr uint32_t IDLE_MS = 600000, DRAW_MS = 44, POLL_MS = 2, MOVE_MS = 300, REVEAL_MS = 1400, CLOSE_MS = 500;
  show("SETUP", SETUP_SHOW_MS);
  static Portal portal(cfg);   // 大きいためスタックを避けて配置
  animate(MOVE_MS, [](float p) {
    canvas.fillScreen(ui::BG);
    ui::movingTitle(canvas, "SETUP", ui::portalLayout(portrait()).title, p);
  });
  ui::PortalState view;
  view.canCancel = cfg.ready();
  const auto draw = [&view](bool full) {
    const uint32_t now = millis();
    seg14::glow.begin(now);
    ui::portal(canvas, view, now, full);
    present();
  };
  // 周囲の検索には数秒かかるため、別のコアで実行
  seg14::glow.instant = true;
  std::string result;
  runCheck({"SCAN", [](std::string&) { portal.begin(); return ui::BOOT_OK; }}, result, [&] { draw(true); });
  view.scanning = false;
  view.ssid = portal.ssid;
  view.pass = portal.pass;
  view.reveal = 0;
  // QRがカメラで白飛びしない暗さ。タップ(またはBOOT短押し)で変更
  static constexpr int LEVELS[] = {40, 15, 90, 200};
  constexpr int LEVEL_COUNT = sizeof LEVELS / sizeof LEVELS[0];
  int level = 0;
  lcd.setBrightness(LEVELS[level]);
  uint32_t lastDraw = 0, lastPhone = millis(), revealAt = millis();
  while (!portal.saved()) {
    portal.loop();
    const uint32_t ms = millis();
    const bool phone = portal.phoneConnected();
    if (phone) lastPhone = ms;
    if (phone != view.phone) { view.phone = phone; view.reveal = 0; revealAt = ms; }
    Action a = readTouch(ms);
    if (a == NONE) a = readButton(ms);
    if (a == TAP || a == LEFT) {
      level = (level + 1) % LEVEL_COUNT;
      lcd.setBrightness(LEVELS[level]);
    }
    // 設定済みなら、長押しか一定時間の放置で元の画面に復帰
    if (cfg.ready() && (a == HOLD || ms - lastPhone > IDLE_MS)) break;
    if (ms - lastDraw > DRAW_MS) {
      lastDraw = ms;
      const bool revealing = view.reveal < 1;
      view.reveal = std::min((float)(ms - revealAt) / REVEAL_MS, 1.f);
      draw(revealing);
    }
    delay(POLL_MS);
  }
  const auto poll = [] { portal.loop(); };
  animate(CLOSE_MS, [&](float p) {
    view.reveal = 1 - p;
    view.closing = p;
    ui::portal(canvas, view, millis(), true);
    poll();
  });
  seg14::glow.instant = false;
  const ui::TitleStart title = {"SETUP", ui::portalLayout(portrait()).title};
  if (portal.saved()) restartSaved(title, poll);
  restartWith(title, "EXIT", {"MODE", "NORMAL"}, {"SYS> SETUP CANCELED"}, poll);
}

[[noreturn]] inline void enterSetup(const ui::TitleStart& title) {
  store::requestSetup();
  restartWith(title, "SETUP", {"MODE", "SETUP"}, {"SYS> NEXT MODE SETUP"}, [] {});
}

// 「ブラウザで設定」の画面からの移動。開いたときの動きを逆に再生
[[noreturn]] inline void closeWebGuide(const std::string& ip, bool online) {
  constexpr uint32_t CLOSE_MS = 500;
  animate(CLOSE_MS, [&](float p) {
    const uint32_t now = millis();
    canvas.fillScreen(ui::BG);
    seg14::glow.begin(now);
    ui::webGuide(canvas, ip, online, now, (1 - p) * ui::WEB_OPEN_MS);
  });
  enterSetup({"WEB", ui::portalLayout(portrait()).title});
}
