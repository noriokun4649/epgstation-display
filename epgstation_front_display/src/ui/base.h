#pragma once
// 画面描画の共通部品
#include <LovyanGFX.hpp>
#include <cstdint>

namespace ui {
constexpr uint32_t BG = 0x020808u, ON = 0x52FFD8u, MID = 0x1FA088u, OFF = 0x08211Du;
constexpr uint32_t RED = 0xFF4030u, AMBER = 0xFFB020u, WHITE = 0xFFFFFFu;

struct Rect {
  int x, y, w, h;
  bool has(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct Point { int x, y; };

// 条件による色の選択
inline uint32_t colorIf(bool condition, uint32_t color, uint32_t other) {
  if (condition) return color;
  return other;
}

// 始めと終わりが緩やかな動き (progress: 0〜1)
inline float ease(float progress) {
  constexpr float SQUARE = 3, CUBE = 2;  // 3次式の係数
  return progress * progress * (SQUARE - CUBE * progress);
}

inline bool moving = false;  // 直前の描画に、流れる文字があったか

inline bool tall(LGFX_Sprite& g) { return g.height() > g.width(); }
}  // namespace ui
