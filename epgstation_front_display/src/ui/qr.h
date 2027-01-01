#pragma once
// QRの表示
#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>
#include "base.h"

namespace ui {
constexpr int QR_SIZE = 145, QR_MARGIN = 8;  // QR_SIZEは29マス x 5px

// 余白を含むQRの範囲。横画面は左、縦画面は上
inline Rect qrRect(bool portrait) {
  constexpr int X = 5, Y = 5, TALL_Y = 18, SIZE = QR_SIZE + QR_MARGIN * 2;
  if (portrait) return {X, TALL_Y, SIZE, SIZE};
  return {X, Y, SIZE, SIZE};
}

// QRの描画。白飛びを防ぐため、明るい部分は灰色
inline void drawQr(LGFX_Sprite& g, const std::string& code) {
  constexpr uint32_t LIGHT = 0x909090u;
  constexpr int QR_VERSION = 3;
  constexpr uint16_t WHITE_565 = 0xFFFF;
  const Rect r = qrRect(tall(g));
  g.fillRect(r.x, r.y, r.w, r.h, LIGHT);
  g.qrcode(code.c_str(), r.x + QR_MARGIN, r.y + QR_MARGIN, QR_SIZE, QR_VERSION);
  for (int y = r.y; y < r.y + r.h; ++y)
    for (int x = r.x; x < r.x + r.w; ++x)
      if (g.readPixel(x, y) == WHITE_565) g.drawPixel(x, y, LIGHT);
}

// 左上から斜めに、1マスずつQRを出す動き (progress: 0〜1)。出ていないマスを隠し、出た直後のマスは点灯
inline void revealQr(LGFX_Sprite& g, float progress) {
  constexpr int CELL = 5, OFFSET = QR_MARGIN % CELL - CELL;  // QRのマスに合わせた区切りの始まり
  constexpr int COLUMN_SEED = 7, ROW_SEED = 13, JITTER = 11;  // 順番のばらつき (マス)
  constexpr float LIT = 0.1f;                                 // 点灯している長さ
  if (progress >= 1) return;
  const Rect r = qrRect(tall(g));
  const int cells = (r.w - OFFSET + CELL - 1) / CELL;
  const float last = (cells - 1) * 2 + JITTER - 1;
  g.setClipRect(r.x, r.y, r.w, r.h);
  for (int row = 0; row < cells; ++row) for (int column = 0; column < cells; ++column) {
    const int order = row + column + (column * row + column * COLUMN_SEED + row * ROW_SEED) % JITTER;
    const float age = progress - order / last * (1 - LIT);
    if (age >= LIT) continue;
    g.fillRect(r.x + OFFSET + column * CELL, r.y + OFFSET + row * CELL, CELL, CELL, colorIf(age > 0, ON, BG));
  }
  g.clearClipRect();
}
}  // namespace ui
