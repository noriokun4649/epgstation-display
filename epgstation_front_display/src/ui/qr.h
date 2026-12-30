#pragma once
// QRの表示
#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>
#include "base.h"

namespace ui {
// QRの描画。横画面は左、縦画面は上。白飛びを防ぐため、明るい部分は灰色
inline void drawQr(LGFX_Sprite& g, const std::string& code) {
  constexpr uint32_t LIGHT = 0x909090u;
  constexpr int Q = 145, M = 8, X = 5, Y = 5, TALL_Y = 18;  // Qは29マス x 5px、Mは余白
  constexpr int QR_VERSION = 3;
  constexpr uint16_t WHITE_565 = 0xFFFF;
  int y0 = Y;
  if (tall(g)) y0 = TALL_Y;
  g.fillRect(X, y0, Q + M * 2, Q + M * 2, LIGHT);
  g.qrcode(code.c_str(), X + M, y0 + M, Q, QR_VERSION);
  for (int y = y0; y < y0 + Q + M * 2; ++y)
    for (int x = X; x < X + Q + M * 2; ++x)
      if (g.readPixel(x, y) == WHITE_565) g.drawPixel(x, y, LIGHT);
}
}  // namespace ui
