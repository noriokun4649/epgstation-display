#pragma once
// 設定モードの進行
#include <Arduino.h>
#include "../network/ota.h"
#include "../network/portal.h"
#include "../ui/ui.h"
#include "input.h"
#include "screen.h"

// 復帰しない待機
[[noreturn]] inline void halt() {
  constexpr uint32_t WAIT_MS = 1000;
  while (true) delay(WAIT_MS);
}

constexpr uint32_t SETUP_SHOW_MS = 10;
[[noreturn]] inline void runSetup() {
  constexpr uint32_t IDLE_MS = 600000, DRAW_MS = 250, POLL_MS = 2;
  show("SETUP", SETUP_SHOW_MS);
  static Portal portal(cfg);   // 大きいためスタックを避けて配置
  portal.begin();
  // QRがカメラで白飛びしない暗さ。タップ(またはBOOT短押し)で変更
  static constexpr int LEVELS[] = {40, 15, 90, 200};
  constexpr int LEVEL_COUNT = sizeof LEVELS / sizeof LEVELS[0];
  int level = 0;
  lcd.setBrightness(LEVELS[level]);
  uint32_t lastDraw = 0, lastPhone = millis();
  while (!portal.finished()) {
    portal.loop();
    const uint32_t ms = millis();
    const bool phone = portal.phoneConnected();
    if (phone) lastPhone = ms;
    Action a = readTouch(ms);
    if (a == NONE) a = readButton(ms);
    if (a == TAP || a == LEFT) {
      level = (level + 1) % LEVEL_COUNT;
      lcd.setBrightness(LEVELS[level]);
    }
    // 設定済みなら、長押しか一定時間の放置で元の画面に復帰
    if (cfg.ready() && !portal.saved() && (a == HOLD || ms - lastPhone > IDLE_MS)) break;
    if (ms - lastDraw > DRAW_MS) {
      lastDraw = ms;
      ui::portal(canvas, portal.ssid, portal.pass, phone, portal.saved(), cfg.ready());
      canvas.pushSprite(0, 0);
    }
    delay(POLL_MS);
  }
  ESP.restart();
  halt();
}

inline void enterSetup() {
  ota::confirm();  // 操作できているので、今の版を確定
  store::requestSetup();
  ESP.restart();
}
