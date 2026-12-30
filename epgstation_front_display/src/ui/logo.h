#pragma once
// 局ロゴ (PNG) の画像への変換と描画
#include <LovyanGFX.hpp>
#include <algorithm>
#include <memory>
#include "../model/state.h"

namespace ui {
constexpr int LOGO_W = 64, LOGO_H = 36;

// 変換できない画像と、空の画像はnullptr
inline std::shared_ptr<const Logo> decodeLogo(const uint8_t* png, size_t size, uint32_t background) {
  constexpr size_t WIDTH_AT = 16, HEIGHT_AT = 20, HEADER_BYTES = 24;  // PNGの先頭にある大きさの位置
  constexpr int COLOR_BITS = 16, BYTE_BITS = 8, NUMBER_BYTES = 4, MAX_SIDE = 1024;
  if (size < HEADER_BYTES) return nullptr;
  const auto number = [png](size_t at) {
    uint32_t value = 0;
    for (int i = 0; i < NUMBER_BYTES; ++i) value = value << BYTE_BITS | png[at + i];
    return value;
  };
  const uint32_t w = number(WIDTH_AT), h = number(HEIGHT_AT);
  if (!w || !h || w > MAX_SIDE || h > MAX_SIDE) return nullptr;
  const float scale = std::min({(float)LOGO_W / w, (float)LOGO_H / h, 1.f});

  LGFX_Sprite sprite;
  sprite.setPsram(true);
  sprite.setColorDepth(COLOR_BITS);
  if (!sprite.createSprite(LOGO_W, LOGO_H)) return nullptr;
  sprite.fillScreen(background);
  if (!sprite.drawPng(png, size, (LOGO_W - (int)(w * scale)) / 2, (LOGO_H - (int)(h * scale)) / 2, 0, 0, 0, 0, scale, scale))
    return nullptr;
  auto logo = std::make_shared<Logo>();
  const uint16_t* pixels = (const uint16_t*)sprite.getBuffer();
  logo->pixels.assign(pixels, pixels + LOGO_W * LOGO_H);
  // 4画素の平均での縮小
  constexpr int HALF = 2, SHARE = HALF * HALF;
  for (int y = 0; y < LOGO_H; y += HALF) for (int x = 0; x < LOGO_W; x += HALF) {
    int r = 0, g = 0, b = 0;
    for (int dy = 0; dy < HALF; ++dy) for (int dx = 0; dx < HALF; ++dx) {
      const auto c = sprite.readPixelRGB(x + dx, y + dy);
      r += c.r; g += c.g; b += c.b;
    }
    logo->half.push_back(lgfx::getSwap16(lgfx::color565(r / SHARE, g / SHARE, b / SHARE)));
  }
  constexpr int MIN_DRAWN = LOGO_W * LOGO_H / 50;  // これより少なければ、隅の点だけの空の画像
  sprite.fillScreen(background);
  const uint16_t empty = pixels[0];
  const int drawn = std::count_if(logo->pixels.begin(), logo->pixels.end(), [empty](uint16_t p) { return p != empty; });
  if (drawn < MIN_DRAWN) return nullptr;
  return logo;
}

inline void drawPixels(LGFX_Sprite& g, const std::vector<uint16_t>& pixels, int x, int y, int w, int h, uint32_t background) {
  g.pushImage(x, y, w, h, (const lgfx::swap565_t*)pixels.data());
  for (int cx : {x, x + w - 1}) for (int cy : {y, y + h - 1}) g.drawPixel(cx, cy, background);  // 角の丸み
}
inline void drawLogo(LGFX_Sprite& g, const Logo& logo, int x, int y, uint32_t background) {
  drawPixels(g, logo.pixels, x, y, LOGO_W, LOGO_H, background);
}
constexpr int SMALL_LOGO_W = LOGO_W / 2, SMALL_LOGO_H = LOGO_H / 2;
inline void drawSmallLogo(LGFX_Sprite& g, const Logo& logo, int x, int y, uint32_t background) {
  drawPixels(g, logo.half, x, y, SMALL_LOGO_W, SMALL_LOGO_H, background);
}
}  // namespace ui
