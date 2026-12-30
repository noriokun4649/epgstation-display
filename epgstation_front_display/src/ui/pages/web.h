#pragma once
// ブラウザでの設定の案内と、確認番号
#include <LovyanGFX.hpp>
#include <string>
#include "../../font/font.h"
#include "../base.h"
#include "../qr.h"
#include "../seg14.h"

namespace ui {
// ブラウザで設定するための案内
inline Rect wifiButton(bool portrait) {
  constexpr Rect WIDE = {174, 116, 136, 42}, TALL = {10, 262, 152, 40};
  if (portrait) return TALL;
  return WIDE;
}
inline void webGuide(LGFX_Sprite& g, const std::string& ip) {
  constexpr int LINE = 20, RADIUS = 6;
  constexpr Point WIDE = {176, 12}, TALL = {12, 188};
  Point p = WIDE;
  if (tall(g)) p = TALL;
  drawQr(g, "http://" + ip + "/");
  g.setFont(&font16);
  g.setTextDatum(lgfx::top_left);
  g.setTextColor(AMBER); g.drawString("ブラウザで設定", p.x, p.y);
  g.setTextColor(WHITE); g.drawString("QRを読むか開く", p.x, p.y + LINE);
  g.setTextColor(ON);    g.drawString(ip.c_str(), p.x, p.y + LINE * 2);
  const Rect b = wifiButton(tall(g));
  g.drawRoundRect(b.x, b.y, b.w, b.h, RADIUS, ON);
  g.setTextDatum(lgfx::middle_center);
  g.drawString("Wi-Fi再設定", b.x + b.w / 2, b.y + b.h / 2);
}

// ブラウザの登録に使う確認番号
inline void code(LGFX_Sprite& g, const std::string& digits) {
  constexpr int CELLS = 6, W = 20, H = 40, PITCH = 26, TITLE_DY = 44, NOTE_DY = 36;
  const int cx = g.width() / 2, cy = g.height() / 2;
  g.fillScreen(BG);
  seg14::text(g, cx - (PITCH * CELLS - (PITCH - W)) / 2, cy - H / 2, W, H, PITCH, digits.c_str(), CELLS, ON, OFF);
  g.setFont(&font16);
  g.setTextDatum(lgfx::middle_center);
  g.setTextColor(AMBER); g.drawString("ブラウザの確認番号", cx, cy - TITLE_DY);
  g.setTextColor(MID);   g.drawString("3分間有効です", cx, cy + NOTE_DY);
}
}  // namespace ui
