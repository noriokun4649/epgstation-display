#pragma once
// ボタンの長押しで設定モードに入る操作
#include <Arduino.h>
#include <algorithm>
#include "../ui/ui.h"
#include "input.h"
#include "screen.h"
#include "setup_mode.h"

inline bool setupPressed() { return buttons[0].pressed() || buttons[1].pressed(); }

// カウントダウンの表示。数え終わる前に離したら、枠を閉じて復帰
inline void countSetup() {
  constexpr uint32_t COUNT_MS = 3000, SECOND_MS = 1000, CLOSE_MS = 260;
  setFast(true);
  const uint32_t start = millis();
  uint32_t elapsed = 0;
  while (elapsed < COUNT_MS) {
    if (!setupPressed()) {
      animate(CLOSE_MS, [](float p) {
        canvas.fillScreen(ui::BG);
        ui::closeUnit(canvas, ui::setupHoldLayout(portrait()).frame, ui::AMBER, p);
      });
      seg14::glow.restart();
      return;
    }
    const int count = (COUNT_MS - elapsed + SECOND_MS - 1) / SECOND_MS;
    ui::setupHold(canvas, (float)elapsed / COUNT_MS, count, elapsed, 0);
    present();
    elapsed = millis() - start;
  }
  // BOOTを押したままの再起動を防ぐため、離すまで待機
  const uint32_t doneAt = millis();
  uint32_t done = 1;
  while (setupPressed() || done < ui::SETUP_HOLD_FADE_MS) {
    ui::setupHold(canvas, 1, 0, COUNT_MS, done);
    present();
    done = std::max<uint32_t>(millis() - doneAt, 1);
  }
  enterSetup({"SETUP", ui::centerPlace(canvas, ui::TITLE_CELLS)});
}

// 毎回の呼び出しで、押している長さを確認。戻り値は、カウントダウンを出したか
inline bool watchSetupHold(uint32_t ms) {
  constexpr uint32_t START_MS = 2000;
  static uint32_t downAt = 0;
  if (!setupPressed()) { downAt = 0; return false; }
  if (!downAt) downAt = stamp(ms);
  if (ms - downAt < START_MS) return false;
  downAt = 0;
  countSetup();
  return true;
}
