#pragma once
// 技適マーク。証明規則の様式第7号の寸法比に従った描画
#include <LovyanGFX.hpp>
#include <cmath>
#include <cstdint>
#include <string>
#include "../font/font.h"
#include "base.h"
#include "seg14.h"

namespace ui {
// 様式の目盛りAを1とした座標での、マークの内側かどうかの判定。円の中心は(4, 4)
inline bool insideMark(float x, float y) {
  constexpr float CENTER = 4, OUTER = 3, INNER = 2.6f, GAP_BOTTOM = 5.05f;
  constexpr float SLOPE = 0.235f, THICK = 0.41f, UPPER = 4.0f, LOWER = 4.873f;      // 稲妻の斜めの線
  constexpr float BOLT_LEFT = 3.8f, BOLT_RIGHT = 4.2f;
  constexpr float BAR_LEFT = 2.4f, BAR_RIGHT = 5.6f, BAR1_TOP = 4.2f, BAR1_BOTTOM = 4.7f, BAR2_TOP = 5, BAR2_BOTTOM = 5.5f;
  constexpr float STEM_LEFT = 3.7f, STEM_RIGHT = 4.3f, STEM_BOTTOM = 6.3f;
  const auto within = [](float v, float from, float to) { return v >= from && v <= to; };
  const float dx = x - CENTER, dy = y - CENTER, distance = dx * dx + dy * dy;
  if (distance > OUTER * OUTER) return false;
  const float upper = UPPER - SLOPE * x, lower = LOWER - SLOPE * x;  // 斜めの線の下端
  const bool gap = x > CENTER && within(y, lower, GAP_BOTTOM);
  if (distance >= INNER * INNER && !gap) return true;
  if (x <= BOLT_RIGHT && within(y, upper - THICK, upper)) return true;
  if (x >= BOLT_LEFT && within(y, lower - THICK, lower)) return true;
  if (within(x, BOLT_LEFT, BOLT_RIGHT) && within(y, upper - THICK, lower)) return true;
  if (within(x, BAR_LEFT, BAR_RIGHT) && (within(y, BAR1_TOP, BAR1_BOTTOM) || within(y, BAR2_TOP, BAR2_BOTTOM))) return true;
  return within(x, STEM_LEFT, STEM_RIGHT) && within(y, BAR2_TOP, STEM_BOTTOM);
}

// 円の左上を(x, y)、直径をsizeとする描画。1画素を分割して輪郭を滑らかに表示
inline void drawMark(LGFX_Sprite& g, int x, int y, int size, uint32_t color) {
  constexpr int PARTS = 3;
  constexpr float DIAMETER = 6, MARGIN = 1, HALF = 0.5f;
  const float unit = DIAMETER / (size * PARTS);
  for (int row = 0; row < size; ++row) for (int column = 0; column < size; ++column) {
    int inside = 0;
    for (int i = 0; i < PARTS * PARTS; ++i)
      inside += insideMark(MARGIN + (column * PARTS + i % PARTS + HALF) * unit, MARGIN + (row * PARTS + i / PARTS + HALF) * unit);
    if (inside) g.drawPixel(x + column, y + row, seg14::mix(BG, color, (float)inside / (PARTS * PARTS)));
  }
}

// 四角で囲んだRと、14セグメントの番号の配置。高さは共通
struct NumberLayout { Point at; int boxW, h, gap, digitW, pitch; };
inline void drawCertificationNumber(LGFX_Sprite& g, const std::string& number, const NumberLayout& l) {
  g.setFont(&font16);
  g.setTextColor(ON);
  g.setTextDatum(lgfx::middle_center);
  g.drawRect(l.at.x, l.at.y, l.boxW, l.h, ON);
  g.drawString("R", l.at.x + l.boxW / 2, l.at.y + l.h / 2);
  seg14::text(g, l.at.x + l.boxW + l.gap, l.at.y, l.digitW, l.h, l.pitch, number.c_str(), number.size(), ON, OFF);
}
}  // namespace ui
