#pragma once
// 蛍光表示管(VFD)風の14セグメント文字。消灯セグメントも薄く描画
#include <LovyanGFX.hpp>
#include <cctype>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace seg14 {
// 文字が変わったときに、消灯の状態から1文字ずつ点灯。画面上の位置ごとに記録
class Glow {
  static constexpr int CELLS = 16;
  static constexpr uint32_t FADE_MS = 180;
  struct Cell { int x = -1, y = -1; char c = 0; uint32_t at = 0, frame = 0; };
  Cell cells_[CELLS];
  uint32_t now_ = 0, frame_ = 1, end_ = 0;
  int order_ = 0;
  bool enabled_ = false;

 public:
  uint32_t delayMs = 120, stepMs = 40;  // 画面が出てから最初の文字までと、文字の間隔

  bool instant = false;                 // 現れた文字と変わった文字の、点灯済みとしての表示

  // 描画前に毎回必要な呼び出し。なければ常に点灯
  void begin(uint32_t ms) {
    enabled_ = true;
    now_ = ms;
    ++frame_;
    order_ = 0;
  }
  // 次の描画を、画面が出た直後として処理
  void restart() { for (Cell& c : cells_) c = Cell(); }
  bool settled() const { return !enabled_ || (int32_t)(now_ - end_) >= 0; }

  // 点灯の割合 (0〜1)
  float level(int x, int y, char c) {
    if (!enabled_) return 1;
    Cell* cell = std::find_if(cells_, cells_ + CELLS, [&](const Cell& o) { return o.x == x && o.y == y; });
    if (cell == cells_ + CELLS)  // 一番長く描いていない場所を再利用
      cell = std::min_element(cells_, cells_ + CELLS, [](const Cell& a, const Cell& b) { return a.frame < b.frame; });
    const bool appeared = cell->x != x || cell->y != y || cell->frame + 1 != frame_;
    if (appeared || cell->c != c) {
      cell->at = now_;
      if (c != ' ') cell->at += order_++ * stepMs;
      if (appeared) cell->at += delayMs;
      if (instant) cell->at = now_ - FADE_MS;
      if (c != ' ' && (int32_t)(cell->at + FADE_MS - end_) > 0) end_ = cell->at + FADE_MS;  // 最後に点く文字が基準
    }
    cell->x = x; cell->y = y; cell->c = c; cell->frame = frame_;
    const int32_t t = now_ - cell->at;
    return std::min(std::max((float)t / FADE_MS, 0.f), 1.f);
  }
};
inline Glow glow;

inline uint32_t mix(uint32_t from, uint32_t to, float rate) {
  constexpr int COLOR_BITS = 24, BYTE_BITS = 8;
  constexpr uint32_t BYTE_MASK = 0xFF;
  uint32_t color = 0;
  for (int shift = 0; shift < COLOR_BITS; shift += BYTE_BITS) {
    const int a = from >> shift & BYTE_MASK, b = to >> shift & BYTE_MASK;
    color |= (uint32_t)(a + (b - a) * rate) << shift;
  }
  return color;
}

// bit: 0=A上 1=B右上 2=C右下 3=D下 4=E左下 5=F左上 6=G1中左 7=G2中右
//      8=H左上斜 9=I上縦 10=J右上斜 11=K左下斜 12=L下縦 13=M右下斜
constexpr char ALL = '*';  // 全セグメントの点灯
inline uint16_t glyph(char c) {
  constexpr uint16_t HYPHEN = 0x00C0, FULL = 0x3FFF;
  static const uint16_t num[] = {
    0x003F, 0x0006, 0x00DB, 0x00CF, 0x00E6, 0x00ED, 0x00FD, 0x0007, 0x00FF, 0x00EF};
  static const uint16_t alpha[] = {
    0x00F7, 0x128F, 0x0039, 0x120F, 0x00F9, 0x0071, 0x00BD, 0x00F6, 0x1209, // A-I
    0x001E, 0x2470, 0x0038, 0x0536, 0x2136, 0x003F, 0x00F3, 0x203F, 0x20F3, // J-R
    0x00ED, 0x1201, 0x003E, 0x0C30, 0x2836, 0x2D00, 0x1500, 0x0C09};        // S-Z
  if (c >= '0' && c <= '9') return num[c - '0'];
  c = toupper((unsigned char)c);
  if (c >= 'A' && c <= 'Z') return alpha[c - 'A'];
  if (c == '-') return HYPHEN;
  if (c == ALL) return FULL;
  return 0;
}

inline uint32_t colorOf(bool lit, uint32_t on, uint32_t off) {
  if (lit) return on;
  return off;
}

// 1本のセグメント。両端が45度に尖った線を、clipの範囲で切り落とした形
struct Segment {
  struct Box { float left, top, right, bottom; };
  float x0, y0, x1, y1;
  Box clip;

  void draw(lgfx::LGFXBase& g, float radius, uint32_t color) const {
    constexpr int OPAQUE = 255;
    constexpr float EDGE = 0.5f, DIAGONAL = 0.7071f;  // EDGEは、輪郭をぼかす幅の半分
    const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, length = std::hypot(x1 - x0, y1 - y0);
    const float ux = (x1 - x0) / length, uy = (y1 - y0) / length;
    // 輪郭までの距離。内側が負
    const auto distance = [&](float x, float y) {
      const float along = std::fabs((x - cx) * ux + (y - cy) * uy), across = std::fabs((x - cx) * uy - (y - cy) * ux);
      const float line = std::max(across - radius, (along + across - length / 2) * DIAGONAL);
      return std::max({line, clip.left - x, x - clip.right, clip.top - y, y - clip.bottom});
    };
    const float margin = radius + 1;
    const int left = std::floor(std::max(std::min(x0, x1) - margin, clip.left - 1));
    const int right = std::ceil(std::min(std::max(x0, x1) + margin, clip.right + 1));
    const int top = std::floor(std::max(std::min(y0, y1) - margin, clip.top - 1));
    const int bottom = std::ceil(std::min(std::max(y0, y1) + margin, clip.bottom + 1));
    for (int y = top; y <= bottom; ++y) for (int x = left; x <= right; ++x) {
      const int alpha = std::min(std::max(EDGE - distance(x, y), 0.f), 1.f) * OPAQUE;
      if (alpha) g.fillRectAlpha(x, y, 1, 1, alpha, color);
    }
  }
};

inline void rasterize(lgfx::LGFXBase& g, float x, float y, float w, float h, char c,
                      uint32_t on, uint32_t off) {
  constexpr float THICKNESS = 0.14f, GAP = 0.5f;  // 幅に対する線の太さ、線の半径に対する隙間
  constexpr float MIN_GAP = 0.8f;
  constexpr int SEGMENTS = 14;
  // にじまないよう、線の太さと位置を画素に合わせて配置
  const float thick = std::round(w * THICKNESS), r = thick / 2, side = (thick - 1) / 2;
  const float gap = std::max(r * GAP, MIN_GAP), inner = r + gap;
  const float l = x + side, rr = x + w - 1 - side, t = y + side, b = y + h - 1 - side;
  const float mx = l + std::round((rr - l) / 2), my = t + std::round((b - t) / 2);
  const Segment::Box all = {x - 1, y - 1, x + w, y + h};
  const Segment::Box upperLeft = {l + inner, t + inner, mx - inner, my - inner}, upperRight = {mx + inner, t + inner, rr - inner, my - inner};
  const Segment::Box lowerLeft = {l + inner, my + inner, mx - inner, b - inner}, lowerRight = {mx + inner, my + inner, rr - inner, b - inner};
  // 斜めの線は、四隅の枠の対角線
  const auto diagonal = [](const Segment::Box& q, bool falling) {
    const float dx = q.right - q.left, dy = q.bottom - q.top;  // 端は枠で切るため、線は長め
    if (falling) return Segment{q.left - dx, q.top - dy, q.right + dx, q.bottom + dy, q};
    return Segment{q.left - dx, q.bottom + dy, q.right + dx, q.top - dy, q};
  };
  const Segment s[SEGMENTS] = {
    {l + gap, t, rr - gap, t, all},   {rr, t + gap, rr, my - gap, all},
    {rr, my + gap, rr, b - gap, all}, {l + gap, b, rr - gap, b, all},
    {l, my + gap, l, b - gap, all},   {l, t + gap, l, my - gap, all},
    {l + gap, my, mx - gap, my, all}, {mx + gap, my, rr - gap, my, all},
    diagonal(upperLeft, true), {mx, t, mx, my - gap, {x, t + inner, x + w, my}}, diagonal(upperRight, false),
    diagonal(lowerLeft, false), {mx, my + gap, mx, b, {x, my, x + w, b - inner}}, diagonal(lowerRight, true)};
  const uint16_t bits = glyph(c);
  for (const bool lit : {false, true}) {
    const uint32_t color = colorOf(lit, on, off);
    for (int i = 0; i < SEGMENTS; ++i)
      if (((bits >> i) & 1) == lit) s[i].draw(g, r, color);
  }
}

// 描いた文字の画像の再利用。線の計算が重いため、同じ文字は転送のみ。背景は無地が前提
class CellCache {
  static constexpr int ENTRIES = 24, MARGIN = 1;  // MARGINは、線の縁のぼかしがはみ出す幅
  struct Entry { int w = 0, h = 0; char c = 0; uint32_t on = 0, off = 0, used = 0; std::vector<lgfx::swap565_t> pixels; };
  Entry entries_[ENTRIES];
  uint32_t clock_ = 0;

 public:
  void draw(lgfx::LGFXBase& g, float x, float y, float w, float h, char c, uint32_t on, uint32_t off) {
    const int left = (int)x - MARGIN, top = (int)y - MARGIN, cw = (int)w + MARGIN * 2, ch = (int)h + MARGIN * 2;
    const bool whole = x == std::floor(x) && y == std::floor(y) && w == std::floor(w) && h == std::floor(h);
    if (!whole || left < 0 || top < 0 || left + cw > g.width() || top + ch > g.height()) {
      rasterize(g, x, y, w, h, c, on, off);
      return;
    }
    Entry* e = std::find_if(entries_, entries_ + ENTRIES, [&](const Entry& o) {
      return o.w == cw && o.h == ch && o.c == c && o.on == on && o.off == off;
    });
    if (e != entries_ + ENTRIES) {
      g.pushImage(left, top, cw, ch, e->pixels.data());
    } else {
      e = std::min_element(entries_, entries_ + ENTRIES, [](const Entry& a, const Entry& b) { return a.used < b.used; });
      rasterize(g, x, y, w, h, c, on, off);
      e->pixels.resize(cw * ch);
      g.readRect(left, top, cw, ch, e->pixels.data());
      e->w = cw; e->h = ch; e->c = c; e->on = on; e->off = off;
    }
    e->used = ++clock_;
  }
};
inline CellCache cells;

inline void draw(lgfx::LGFXBase& g, float x, float y, float w, float h, char c, uint32_t on, uint32_t off) {
  cells.draw(g, x, y, w, h, c, on, off);
}

inline void text(lgfx::LGFXBase& g, float x, float y, float w, float h, float pitch,
                 const char* str, int cells, uint32_t on, uint32_t off) {
  for (int i = 0; i < cells; ++i) {
    char c = ' ';
    if (*str) c = *str++;
    const float left = x + pitch * i;
    draw(g, left, y, w, h, c, mix(off, on, glow.level(left, y, c)), off);
  }
}
}  // namespace seg14
