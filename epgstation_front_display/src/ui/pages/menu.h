#pragma once
// メニュー
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cstdint>
#include <string>
#include "../../font/font.h"
#include "../../model/state.h"
#include "../base.h"
#include "../view.h"

namespace ui {
// メニュー。画面を等分したマスを押して移動
inline int hitMenu(int x, int y, int width, int height) {
  const int cols = View::menuColumns(height > width), rows = (PAGE_COUNT + cols - 1) / cols;
  const int c = std::min(std::max(x * cols / width, 0), cols - 1);
  const int r = std::min(std::max(y * rows / height, 0), rows - 1);
  if (r * cols + c >= PAGE_COUNT) return MENU;  // 余りのマス
  return PAGE_ORDER[r * cols + c];
}
inline std::string menuNote(int page, const State& s) {
  if (page == RESERVES) return std::to_string(s.reserves.size()) + "件";
  if (page == RECORDED) return std::to_string(s.recorded.size()) + "件";
  if (page == TUNERS) {
    const int busy = std::count_if(s.tuners.begin(), s.tuners.end(), [](const Tuner& t) { return t.busy; });
    return std::to_string(busy) + "/" + std::to_string(s.tuners.size());
  }
  if (page == FRONT && !s.recs.empty()) return "録画中";
  if (page == FRONT && !s.watches.empty()) return "視聴中";
  return "";
}
inline void menu(LGFX_Sprite& g, const View& v, const State& s) {
  constexpr int MARGIN = 6, GAP = 3, RADIUS = 8, DY = 10;
  constexpr uint32_t CURSOR = 0x0E5A4Cu;
  const int cols = View::menuColumns(tall(g)), rows = (PAGE_COUNT + cols - 1) / cols;
  const int cw = (g.width() - MARGIN * 2) / cols, ch = (g.height() - MARGIN * 2) / rows;
  g.setFont(&font16);
  g.setTextDatum(lgfx::middle_center);
  for (int i = 0; i < PAGE_COUNT; ++i) {
    const int x = MARGIN + i % cols * cw, y = MARGIN + i / cols * ch, cx = x + cw / 2;
    int cy = y + ch / 2;
    const std::string note = menuNote(PAGE_ORDER[i], s);
    g.drawRoundRect(x + GAP, y + GAP, cw - GAP * 2, ch - GAP * 2, RADIUS, MID);
    if (i == v.cursor) g.fillRoundRect(x + GAP, y + GAP, cw - GAP * 2, ch - GAP * 2, RADIUS, CURSOR);
    if (!note.empty()) {
      g.setTextColor(AMBER);
      g.drawString(note.c_str(), cx, cy + DY);
      cy -= DY;
    }
    g.setTextColor(ON);
    g.drawString(PAGE_NAMES[i], cx, cy);
  }
}
}  // namespace ui
