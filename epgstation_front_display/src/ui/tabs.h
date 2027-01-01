#pragma once
// 画面の上に並ぶ切替のタブ
#include <LovyanGFX.hpp>
#include <vector>
#include "../font/font.h"
#include "base.h"
#include "unit.h"

namespace ui {
struct Tab { Rect area; const char* name; bool enabled = true; };

// 押されたタブの番号。見出しの高さ全体が対象で、選べないタブとタブの外は -1
inline int hitTab(const std::vector<Tab>& tabs, int x, int y) {
  constexpr int BOTTOM = 28;
  if (y >= BOTTOM) return -1;
  for (int i = 0; i < (int)tabs.size(); ++i) {
    const Rect& r = tabs[i].area;
    if (x >= r.x && x < r.x + r.w && tabs[i].enabled) return i;
  }
  return -1;
}

inline void drawTabs(LGFX_Sprite& g, const std::vector<Tab>& tabs, int selected) {
  constexpr int TEXT_DY = 2;
  g.setFont(&font16);
  g.setTextDatum(lgfx::top_center);
  for (int i = 0; i < (int)tabs.size(); ++i) {
    const Rect& r = tabs[i].area;
    const bool shown = i == selected;
    uint32_t text = colorIf(tabs[i].enabled, MID, OFF);
    if (shown) text = BG;
    unitFrame(g, r, colorIf(shown, ON, OFF), shown);
    g.setTextColor(text);
    g.drawString(tabs[i].name, r.x + r.w / 2, r.y + TEXT_DY);
  }
}
}  // namespace ui
