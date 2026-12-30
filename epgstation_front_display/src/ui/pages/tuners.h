#pragma once
// チューナー画面
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cstdint>
#include <string>
#include "../../model/state.h"
#include "../base.h"
#include "../format.h"
#include "../header.h"
#include "../scroll.h"
#include "../tuner_look.h"

namespace ui {
// チューナー1台分の枠。高さに応じて行数を調整
inline void tunerTile(LGFX_Sprite& g, const Rect& r, int number, const Tuner& t, uint32_t ms) {
  constexpr int RADIUS = 4, CAP_H = 4, PAD = 5, TEXT_DY = 6, LINE = 19;
  constexpr int NUMBER_ONLY = 1, WITHOUT_NAME = 2;  // 枠に入る行数
  const TunerLook look = tunerLook(t);
  const bool active = t.busy || t.fault;
  const int x = r.x + PAD, w = r.w - PAD * 2, lines = (r.h - TEXT_DY) / LINE;
  g.drawRoundRect(r.x, r.y, r.w, r.h, RADIUS, look.color);
  if (active) g.fillRoundRect(r.x, r.y, r.w, CAP_H, CAP_H / 2, look.color);
  int y = r.y + TEXT_DY;
  g.setTextDatum(lgfx::top_left);
  g.setTextColor(colorIf(active, look.color, MID));
  g.drawString(std::to_string(number).c_str(), x, y);
  std::string side = t.types;
  uint32_t sideColor = MID;
  if (lines == NUMBER_ONLY) { side = look.text; sideColor = colorIf(active, look.color, MID); }
  if (lines == NUMBER_ONLY && look.color == AMBER) side = "EPG";  // 幅に合わせた短縮
  g.setTextDatum(lgfx::top_right);
  g.setTextColor(sideColor);
  g.drawString(side.c_str(), x + w, y);
  if (lines == NUMBER_ONLY) return;
  y += LINE;
  g.setTextDatum(lgfx::top_left);
  g.setTextColor(colorIf(active, look.color, MID));
  g.drawString(look.text.c_str(), x, y);
  if (t.drops > 0) {
    g.setTextDatum(lgfx::top_right);
    g.setTextColor(RED);
    g.drawString(("!" + std::to_string(t.drops)).c_str(), x + w, y);
  }
  if (lines == WITHOUT_NAME) return;
  std::string name = t.station;
  if (name.empty()) name = t.name;
  marquee(g, name, x, y + LINE, w, TEXT_H, ms, colorIf(active, WHITE, MID));
}

// 全チューナーの一覧パネル。台数に合わせて枠の数と大きさを調整
inline void tuners(LGFX_Sprite& g, const State& s, int64_t now, bool timeOk, uint32_t ms) {
  struct Panel { int y, h, fewColumns, columns; };
  constexpr Panel WIDE = {.y = 30, .h = 136, .fewColumns = 2, .columns = 4};
  constexpr Panel TALL = {.y = 34, .h = 272, .fewColumns = 1, .columns = 2};
  constexpr int X = 8, GAP = 5, FEW = 4, MIDDLE = 6, MIN_ROWS = 2;
  const int n = s.tuners.size();
  const int busy = std::count_if(s.tuners.begin(), s.tuners.end(), [](const Tuner& t) { return t.busy; });
  std::string title = "チューナー";
  const std::string count = std::to_string(busy) + "/" + std::to_string(n);
  std::string right = clockText(now, timeOk);
  if (tall(g)) right = count;  // 縦画面は幅が足りないため時計を省略
  else title += " " + count;
  header(g, title.c_str(), right);
  if (!n) {
    g.setTextDatum(lgfx::middle_center);
    g.setTextColor(ON);
    g.drawString("情報がありません", g.width() / 2, g.height() / 2);
    return;
  }
  Panel p = WIDE;
  if (tall(g)) p = TALL;
  int columns = p.columns;
  if (n <= FEW) columns = p.fewColumns;
  else if (n <= MIDDLE && !tall(g)) --columns;
  const int rows = std::max((n + columns - 1) / columns, MIN_ROWS);
  const int w = (g.width() - X * 2 - GAP * (columns - 1)) / columns, h = (p.h - GAP * (rows - 1)) / rows;
  for (int i = 0; i < n; ++i)
    tunerTile(g, {X + i % columns * (w + GAP), p.y + i / columns * (h + GAP), w, h}, i + 1, s.tuners[i], ms);
}
}  // namespace ui
