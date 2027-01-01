#pragma once
// 伸びる動きの付いたバー
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "base.h"
#include "seg14.h"

namespace ui {
constexpr int BAR_PITCH = 7, BAR_CELL_W = 5;  // バーの1マスの間隔と幅

// restは、pより先の部分の色
inline void bar(LGFX_Sprite& g, int x, int y, int w, int h, float p, uint32_t color, uint32_t rest = OFF) {
  const int n = w / BAR_PITCH, lit = (int)std::lround(p * n);
  for (int i = 0; i < n; ++i) g.fillRect(x + i * BAR_PITCH, y, BAR_CELL_W, h, colorIf(i < lit, color, rest));
}

// バーのfromからto (0〜1) までを、繰り返し走る光。後ろほど暗い尾付き
inline void scanBar(LGFX_Sprite& g, int x, int y, int w, int h, float from, float to, uint32_t color, uint32_t ms) {
  constexpr int TAIL = 5;
  constexpr uint32_t CELL_MS = 45;
  const int n = w / BAR_PITCH, first = std::lround(from * n), count = (int)std::lround(to * n) - first;
  if (count <= 0) return;
  const int head = ms / CELL_MS % (count + TAIL);
  for (int i = 0; i < TAIL; ++i) {
    const int cell = head - i;
    if (cell < 0 || cell >= count) continue;
    g.fillRect(x + (first + cell) * BAR_PITCH, y, BAR_CELL_W, h, seg14::mix(color, OFF, (float)i / TAIL));
  }
}

// 値まで伸びるバーの動き。idはバーごとの番号。画面に出たときは0から、値が大きく変わったときは今の長さから
class BarMotion {
  static constexpr int ITEMS = 8;
  static constexpr uint32_t GROW_MS = 900, GAP_MS = 500;  // GAP_MSより長く描いていなければ、出し直しとして処理
  static constexpr float JUMP = 0.02f;
  struct Item { int id = -1; float from = 0, to = 0; uint32_t start = 0, seen = 0; };
  Item items_[ITEMS];

  static float valueOf(const Item& i, uint32_t ms) {
    return i.from + (i.to - i.from) * ease(std::min((float)(ms - i.start) / GROW_MS, 1.f));
  }

 public:
  float value(int id, float target, uint32_t ms) {
    Item* i = std::find_if(items_, items_ + ITEMS, [&](const Item& o) { return o.id == id; });
    const bool known = i != items_ + ITEMS;
    if (!known) i = std::min_element(items_, items_ + ITEMS, [](const Item& a, const Item& b) { return a.seen < b.seen; });
    if (!known || ms - i->seen > GAP_MS) {
      *i = {id, 0, target, ms, ms};
    } else if (std::fabs(target - i->to) > JUMP) {
      i->from = valueOf(*i, ms);
      i->start = ms;
    }
    i->to = target;
    i->seen = ms;
    if (ms - i->start < GROW_MS) moving = true;
    return valueOf(*i, ms);
  }
};
inline BarMotion barMotion;

constexpr int FRONT_BAR = 0, DISK_BARS = 1;  // バーの番号。ディスクはDISK_BARSからの連番
inline void growingBar(LGFX_Sprite& g, int id, int x, int y, int w, int h, float p, uint32_t color, uint32_t ms) {
  bar(g, x, y, w, h, barMotion.value(id, p, ms), color);
}
}  // namespace ui
