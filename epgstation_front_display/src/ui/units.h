#pragma once
// 接続と再起動の画面で共通の、横に並ぶ3つのユニットとログ
#include <LovyanGFX.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include "base.h"
#include "unit.h"

namespace ui {
constexpr int UNIT_COUNT = 3;
using UnitItems = std::array<BootItem, UNIT_COUNT>;

constexpr uint32_t UNIT_CLOSE_MS = 420, UNIT_CLOSE_STEP_MS = 160;  // ユニットが閉じる時間と、間隔
constexpr uint32_t UNITS_CLOSED_MS = UNIT_CLOSE_STEP_MS * (UNIT_COUNT - 1) + UNIT_CLOSE_MS;  // 全部閉じるまで
constexpr uint32_t UNITS_OPENED_MS = UNITS_CLOSED_MS;  // 閉じる動きと同じ速さで、全部開くまで

inline Rect unitRect(bool portrait, int i) {
  constexpr int WIDE_X = 8, WIDE_Y = 77, WIDE_W = 98, WIDE_H = 37, WIDE_PITCH = 103;
  constexpr int TALL_X = 10, TALL_Y = 157, TALL_W = 152, TALL_H = 25, TALL_PITCH = 27;
  if (portrait) return {TALL_X, TALL_Y + i * TALL_PITCH, TALL_W, TALL_H};
  return {WIDE_X + i * WIDE_PITCH, WIDE_Y, WIDE_W, WIDE_H};
}
inline Rect unitLogRect(bool portrait) {
  constexpr Rect WIDE = {8, 141, 304, 30}, TALL = {10, 276, 160, 40};
  if (portrait) return TALL;
  return WIDE;
}

// ユニット1つ。横画面は名前の下、縦画面は名前の右に状態
inline void unitBox(LGFX_Sprite& g, const Rect& r, int index, const BootItem& item, uint32_t ms) {
  constexpr int PAD_X = 8, NAME_Y = 5, STATUS_BOTTOM = 20, TAG_W = 14;
  if (tall(g)) { unitRow(g, r, item, ms); return; }
  const uint32_t text = unitBody(g, r, item.state, ms);
  dotText(g, item.name, r.x + PAD_X, r.y + NAME_Y, text);
  dotText(g, "0" + std::to_string(index + 1), r.x + r.w - TAG_W, r.y + NAME_Y, text);
  dotText(g, item.result, r.x + PAD_X, r.y + r.h - STATUS_BOTTOM, text, DOT_TALL);
}

// ユニットとログ。openingとclosingは、開き始めと閉じ始めからの時間 (ms)。ユニットは順番に開閉し、ログは古い行から消去
inline void unitPanel(LGFX_Sprite& g, const UnitItems& items, const DotLog& log, uint32_t ms, float opening,
                      float closing = 0) {
  for (int i = 0; i < UNIT_COUNT; ++i) {
    const Rect r = unitRect(tall(g), i);
    const float progress = (closing - i * UNIT_CLOSE_STEP_MS) / UNIT_CLOSE_MS;
    const float opened = (opening - i * UNIT_CLOSE_STEP_MS) / UNIT_CLOSE_MS;
    if (progress > 0) closeUnit(g, r, colorIf(items[i].state == BOOT_ERROR, RED, ON), progress);
    else if (opened < 1) openUnit(g, r, opened);
    else unitBox(g, r, i, items[i], ms);
  }
  Rect area = unitLogRect(tall(g));
  area.h *= std::max(1 - closing / UNITS_CLOSED_MS, 0.f);
  dotLog(g, area, log, ms);
}
}  // namespace ui
