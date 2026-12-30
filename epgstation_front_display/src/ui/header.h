#pragma once
// 画面の見出し
#include <LovyanGFX.hpp>
#include <string>
#include "../font/font.h"
#include "base.h"

namespace ui {
inline void header(LGFX_Sprite& g, const char* title, const std::string& right) {
  g.setFont(&font16);
  g.setTextColor(MID);
  constexpr Point WIDE = {16, 5}, TALL = {20, 7};
  constexpr int LINE_X = 8, LINE_DY = 19;
  Point p = WIDE;
  if (tall(g)) p = TALL;
  g.setTextDatum(lgfx::top_left);  g.drawString(title, p.x, p.y);
  g.setTextDatum(lgfx::top_right); g.drawString(right.c_str(), g.width() - p.x, p.y);
  g.drawFastHLine(LINE_X, p.y + LINE_DY, g.width() - LINE_X * 2, OFF);
}
}  // namespace ui
