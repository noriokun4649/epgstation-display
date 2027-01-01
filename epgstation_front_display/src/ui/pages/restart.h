#pragma once
// 再起動の画面。前面と同じ骨組み
#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>
#include "../bar.h"
#include "../base.h"
#include "../digits.h"
#include "../front_layout.h"
#include "../seg14.h"
#include "../units.h"

namespace ui {
struct RestartState {
  std::string title;
  UnitItems items;
  DotLog log;
  float progress = 0;  // 進み具合 (0〜1)
  float opening = UNITS_OPENED_MS;  // 項目を開き始めてからの時間 (ms)
  float closing = 0;   // 項目を閉じ始めてからの時間 (ms)
};

inline void restarting(LGFX_Sprite& g, const RestartState& s, uint32_t ms) {
  constexpr int CLOCK_CELLS = 4;
  const FrontLayout& l = frontLayout(tall(g));
  g.fillScreen(BG);
  seg14::text(g, l.channel.x, l.channel.y, SEG_W, SEG_H, l.channelPitch, s.title.c_str(), TITLE_CELLS, ON, OFF);
  seg14::text(g, l.clock.x, l.clock.y, SEG_W, SEG_H, SEG_PITCH, "", CLOCK_CELLS, ON, OFF);
  unitPanel(g, s.items, s.log, ms, s.opening, s.closing);
  bar(g, l.bar.x, l.bar.y, l.barW, FRONT_BAR_H, s.progress, ON);
}
}  // namespace ui
