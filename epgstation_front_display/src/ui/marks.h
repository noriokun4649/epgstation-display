#pragma once
// 状態を示す表示灯とマーク
#include <LovyanGFX.hpp>
#include <cstdint>
#include "../font/font.h"
#include "../model/settings.h"
#include "base.h"

namespace ui {
inline void indicator(LGFX_Sprite& g, int x, int y, const char* label, bool on, uint32_t color) {
  g.setFont(&font16);
  g.setTextDatum(lgfx::top_left);
  g.setTextColor(colorIf(on, color, OFF));
  g.drawString(label, x, y);
}

// 扇形のWi-Fiマーク。点く本数が電波の強さ
inline void wifiMark(LGFX_Sprite& g, int x, int y, bool on, int rssi) {
  constexpr int ARCS = 3;
  constexpr int CENTER_DX = 9, CENTER_DY = 14, DOT = 1;
  constexpr int FIRST_RADIUS = 4, PITCH = 4, THICKNESS = 1, FROM = 225, TO = 315;  // 角度は上が270
  const int cx = x + CENTER_DX, cy = y + CENTER_DY;
  int level = ARCS;
  if (rssi <= STRONG_RSSI) level = ARCS - 1;
  if (rssi <= NORMAL_RSSI) level = 1;
  g.fillCircle(cx, cy, DOT, colorIf(on, ON, OFF));
  for (int i = 0; i < ARCS; ++i) {
    const int r = FIRST_RADIUS + i * PITCH;
    g.fillArc(cx, cy, r, r + THICKNESS, FROM, TO, colorIf(on && i < level, ON, OFF));
  }
}

// テレビのマーク。EPGStationとの接続の表示
inline void tvMark(LGFX_Sprite& g, int x, int y, bool on) {
  constexpr int W = 19, H = 11, TOP = 4, RADIUS = 2;                 // 本体。TOPはアンテナの高さ
  constexpr int ANTENNA = 4, STAND_X = 5, STAND_W = 9;
  constexpr int PLAY_X = 8, PLAY_Y = 3, PLAY_W = 4, PLAY_H = 4;      // 画面の中の三角
  const uint32_t color = colorIf(on, ON, OFF);
  const int cx = x + W / 2, top = y + TOP;
  g.drawLine(cx, top, cx - ANTENNA, top - ANTENNA, color);
  g.drawLine(cx, top, cx + ANTENNA, top - ANTENNA, color);
  g.drawRoundRect(x, top, W, H, RADIUS, color);
  g.drawFastHLine(x + STAND_X, top + H, STAND_W, color);
  g.fillTriangle(x + PLAY_X, top + PLAY_Y, x + PLAY_X, top + PLAY_Y + PLAY_H, x + PLAY_X + PLAY_W, top + PLAY_Y + PLAY_H / 2, color);
}

// 右上の角が欠けたSDカードのマーク
inline void cardMark(LGFX_Sprite& g, int x, int y, bool on) {
  constexpr int W = 12, H = 15, CUT = 4, LAST_X = W - 1, LAST_Y = H - 1;
  constexpr int PINS = 3, PIN_X = 3, PIN_Y = 3, PIN_H = 4, PITCH = 2;  // 端子
  const uint32_t color = colorIf(on, ON, OFF);
  g.drawFastHLine(x, y, W - CUT, color);
  g.drawLine(x + LAST_X - CUT, y, x + LAST_X, y + CUT, color);
  g.drawFastVLine(x + LAST_X, y + CUT, H - CUT, color);
  g.drawFastHLine(x, y + LAST_Y, W, color);
  g.drawFastVLine(x, y, H, color);
  for (int i = 0; i < PINS; ++i) g.drawFastVLine(x + PIN_X + i * PITCH, y + PIN_Y, PIN_H, color);
}

// 三角の警告マーク。xは中央
inline void warningMark(LGFX_Sprite& g, int x, int y, uint32_t color) {
  constexpr int H = 15, HALF_W = 9, LINE_X = -1, LINE_W = 2, LINE_Y = 5, LINE_H = 5, DOT_Y = 12, DOT_H = 2;
  g.fillTriangle(x, y, x - HALF_W, y + H, x + HALF_W, y + H, color);
  g.fillRect(x + LINE_X, y + LINE_Y, LINE_W, LINE_H, BG);
  g.fillRect(x + LINE_X, y + DOT_Y, LINE_W, DOT_H, BG);
}
}  // namespace ui
