#pragma once
// 長押しで設定モードに入るまでのカウントダウン
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cstdint>
#include "../../font/font.h"
#include "../base.h"
#include "../seg14.h"
#include "../title.h"
#include "../unit.h"

namespace ui {
constexpr uint32_t SETUP_HOLD_OPEN_MS = 260, SETUP_HOLD_FADE_MS = 300;  // 枠が開く時間と、完了後に枠が消える時間

struct SetupHoldLayout { Rect frame, bar; Point count, hold, next, cancel; const char *holdText, *nextText; };
inline const SetupHoldLayout& setupHoldLayout(bool portrait) {
  static constexpr SetupHoldLayout WIDE = {
    .frame = {8, 8, 304, 156}, .bar = {20, 149, 280, 6}, .count = {284, 17}, .hold = {20, 128}, .next = {}, .cancel = {220, 128},
    .holdText = "長押しでセットアップ", .nextText = ""};
  static constexpr SetupHoldLayout TALL = {
    .frame = {2, 40, 168, 240}, .bar = {12, 262, 148, 6}, .count = {145, 50}, .hold = {12, 198}, .next = {12, 216}, .cancel = {12, 238},
    .holdText = "長押しで", .nextText = "セットアップ"};
  if (portrait) return TALL;
  return WIDE;
}

// 押している長さに応じて、1文字ずつ点灯する見出し (progress: 0〜1)
inline void chargingTitle(LGFX_Sprite& g, const char* s, float progress) {
  constexpr int LEVELS = 8;  // 明るさの段数
  const TitlePlace p = centerPlace(g, TITLE_CELLS);
  for (int i = 0; i < (int)TITLE_CELLS; ++i) {
    const float lit = std::min(std::max(progress * TITLE_CELLS - i, 0.f), 1.f);
    seg14::draw(g, p.x + i * p.pitch, p.y, p.w, p.h, s[i], seg14::mix(OFF, ON, (float)(int)(lit * LEVELS) / LEVELS), OFF);
  }
}

// 区切りのあるバー (progress: 0〜1)
inline void chargingBar(LGFX_Sprite& g, const Rect& r, float progress, uint32_t lit, uint32_t unlit) {
  constexpr int PITCH = 7, GAP = 2;
  const int count = (r.w + GAP) / PITCH;
  for (int i = 0; i < count; ++i) g.fillRect(r.x + i * PITCH, r.y, PITCH - GAP, r.h, colorIf(i < progress * count, lit, unlit));
}

// progressは0〜1、countは残りの秒数、openedは出てからの時間、doneは完了してからの時間 (ms)
inline void setupHold(LGFX_Sprite& g, float progress, int count, uint32_t opened, uint32_t done) {
  constexpr const char* TITLE = "SETUP", *LABEL = "MODE CHANGE", *CANCEL = "離すと中止", *RELEASE = "離すと開始";
  constexpr int PAD = 10, COUNT_W = 15, COUNT_H = 24, RELEASE_DY = 6;
  const SetupHoldLayout& l = setupHoldLayout(tall(g));
  g.fillScreen(BG);
  if (opened < SETUP_HOLD_OPEN_MS) { openUnit(g, l.frame, (float)opened / SETUP_HOLD_OPEN_MS, AMBER); return; }
  const float rest = 1 - std::min((float)done / SETUP_HOLD_FADE_MS, 1.f);
  const auto faded = [rest](uint32_t color) { return seg14::mix(BG, color, rest); };
  chargingTitle(g, TITLE, progress);
  g.setFont(&font16);
  if (done) {
    const TitlePlace title = centerPlace(g, TITLE_CELLS);
    g.setTextDatum(lgfx::top_center);
    g.setTextColor(seg14::mix(ON, BG, rest));
    g.drawString(RELEASE, g.width() / 2, title.y + title.h + RELEASE_DY);
  }
  if (rest <= 0) return;
  unitFrame(g, l.frame, faded(AMBER), false);
  dotText(g, LABEL, l.frame.x + PAD, l.frame.y + PAD, faded(AMBER));
  chargingBar(g, l.bar, progress, faded(AMBER), faded(OFF));
  if (done) return;
  seg14::draw(g, l.count.x, l.count.y, COUNT_W, COUNT_H, '0' + count, AMBER, OFF);
  const auto text = [&g](const char* words, const Point& at, uint32_t color) {
    g.setTextColor(color);
    g.drawString(words, at.x, at.y);
  };
  g.setFont(&font16);
  g.setTextDatum(lgfx::top_left);
  text(l.holdText, l.hold, ON);
  text(l.nextText, l.next, ON);
  text(CANCEL, l.cancel, MID);
}
}  // namespace ui
