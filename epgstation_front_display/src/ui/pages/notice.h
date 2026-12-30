#pragma once
// お知らせの表示
#include <LovyanGFX.hpp>
#include <cstdint>
#include "../../font/font.h"
#include "../../service/notice.h"
#include "../base.h"
#include "../scroll.h"

namespace ui {
// どの画面にも重ねて出すお知らせ
inline void notice(LGFX_Sprite& g, const Notice& n, uint32_t ms) {
  constexpr int MARGIN = 10, H = 68, RADIUS = 8, PAD = 12, TITLE_DY = 12, BODY_DY = 38;
  const int y = (g.height() - H) / 2, w = g.width() - MARGIN * 2;
  uint32_t color = AMBER;
  if (n.alert) color = RED;
  g.fillRoundRect(MARGIN, y, w, H, RADIUS, BG);
  g.drawRoundRect(MARGIN, y, w, H, RADIUS, color);
  g.setFont(&font16);
  marquee(g, n.title, MARGIN + PAD, y + TITLE_DY, w - PAD * 2, TEXT_H, ms, color);
  marquee(g, n.body, MARGIN + PAD, y + BODY_DY, w - PAD * 2, TEXT_H, ms, ON);
}
}  // namespace ui
