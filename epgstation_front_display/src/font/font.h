#pragma once
// 日本語フォント (BIZ UDゴシック、4階調)。データは font_data.cpp (自動生成)
#include <LovyanGFX.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

class JpFont : public lgfx::IFont {
  static constexpr int MAX_SIZE = 24, LEVELS = 4, SOLID = LEVELS - 1, ALPHA_STEP = 85;
  static constexpr int BLOCK = 32;             // blocks_の1つあたりの文字数
  static constexpr uint16_t MISSING = 0x3013;  // 〓
  using Pixel = lgfx::swap565_t;
  using Pixels = std::array<uint8_t, MAX_SIZE * MAX_SIZE>;

  // 展開した文字の再利用。番号の下の桁が同じ文字は、新しい方だけを保持
  struct Glyph { int index = -1; Pixels pixels; };
  static constexpr int CACHE_SIZE = 256;
  static std::vector<Glyph>& cache(int size) {
    static std::vector<Glyph> small(CACHE_SIZE), large(CACHE_SIZE);
    if (size == MAX_SIZE) return large;
    return small;
  }

  const uint16_t* codes_;
  const uint32_t* blocks_;   // BLOCK文字ごとの位置
  const uint16_t* offsets_;  // その位置からの差
  const uint8_t* chances_;   // 周囲の画素ごとの、判定が0になる確率 (256分の1単位)
  const uint8_t* bits_;
  int count_, size_, baseline_;

  int find(uint16_t code) const {
    const uint16_t* end = codes_ + count_;
    const uint16_t* it = std::lower_bound(codes_, end, code);
    if (it == end || *it != code) return -1;
    return it - codes_;
  }
  int width(uint16_t code) const {
    constexpr uint16_t ASCII_END = 0x7F;
    if (code < ASCII_END) return size_ / 2;
    return size_;
  }
  // レンジ符号の読み取り。chanceは0が出る確率
  struct Reader {
    static constexpr int BYTE_BITS = 8, FIRST_BYTES = 4;
    static constexpr uint32_t TOP = 1u << 24;
    const uint8_t* next;
    uint32_t range = UINT32_MAX, value = 0;

    explicit Reader(const uint8_t* p) : next(p) {
      for (int i = 0; i < FIRST_BYTES; ++i) value = value << BYTE_BITS | *next++;
    }
    bool read(uint32_t chance) {
      const uint32_t bound = (range >> BYTE_BITS) * chance;
      const bool bit = value >= bound;
      if (bit) { value -= bound; range -= bound; } else range = bound;
      while (range < TOP) { range <<= BYTE_BITS; value = value << BYTE_BITS | *next++; }
      return bit;
    }
  };

  // 周囲の6画素 (左、上、右上、左上、2つ左、2つ上) から次の画素の確率を選んで展開
  void decode(int index, int w, uint8_t* out) const {
    constexpr int LEFT = 2, TOP = 2, RIGHT = 1, STRIDE = MAX_SIZE + LEFT + RIGHT;
    constexpr int BRANCHES = 3;  // 0か、3か、1かの順の判定
    uint8_t work[STRIDE * (MAX_SIZE + TOP)] = {};  // 外側は0
    Reader reader(bits_ + blocks_[index / BLOCK] + offsets_[index]);
    for (int y = 0; y < size_; ++y) {
      uint8_t* p = work + (y + TOP) * STRIDE + LEFT;
      const uint8_t *up = p - STRIDE, *up2 = up - STRIDE;
      for (int x = 0; x < w; ++x) {
        int context = 0;
        for (const int level : {p[x - 1], up[x], up[x + 1], up[x - 1], p[x - 2], up2[x]}) context = context * LEVELS + level;
        const uint8_t* chance = chances_ + context * BRANCHES;
        if (!reader.read(chance[0])) continue;
        if (!reader.read(chance[1])) p[x] = SOLID;
        else p[x] = 1 + reader.read(chance[2]);
      }
      out = std::copy(p, p + w, out);
    }
  }

  const uint8_t* pixels(int index, int w) const {
    Glyph& g = cache(size_)[index % CACHE_SIZE];
    if (g.index != index) {
      decode(index, w, g.pixels.data());
      g.index = index;
    }
    return g.pixels.data();
  }

 public:
  constexpr JpFont(const uint16_t* codes, const uint32_t* blocks, const uint16_t* offsets, const uint8_t* chances,
                   const uint8_t* bits, int count, int size, int baseline)
      : codes_(codes), blocks_(blocks), offsets_(offsets), chances_(chances), bits_(bits),
        count_(count), size_(size), baseline_(baseline) {}

  void getDefaultMetric(lgfx::FontMetrics* m) const override {
    m->height = m->y_advance = size_;
    m->baseline = baseline_;
    m->y_offset = -baseline_;
    m->x_offset = 0;
  }
  bool updateFontMetric(lgfx::FontMetrics* m, uint16_t code) const override {
    m->width = m->x_advance = width(code);
    m->x_offset = 0;
    return true;  // ない文字は〓
  }
  // 背景の塗りと文字の拡大には非対応
  size_t drawChar(lgfx::LGFXBase* g, int32_t x, int32_t y, uint16_t code, const lgfx::TextStyle* style,
                  lgfx::FontMetrics* m, int32_t&) const override {
    const int w = width(code);
    y += m->y_offset;
    int32_t cx, cy, cw, ch;
    g->getClipRect(&cx, &cy, &cw, &ch);
    if (x >= cx + cw || x + w <= cx || y >= cy + ch || y + size_ <= cy) return w;
    int index = find(code);
    if (index < 0) index = find(MISSING);
    if (index < 0) return w;
    const uint8_t* glyph = pixels(index, w);
    // 1文字分をまとめて合成。1画素ずつの描画より高速
    const int left = std::max(x, cx), right = std::min(x + w, cx + cw);
    const int top = std::max(y, cy), bottom = std::min(y + size_, cy + ch), columns = right - left;
    const lgfx::argb8888_t color(style->fore_rgb888);
    const auto faded = [&](int level) {
      return lgfx::effect_fill_alpha(lgfx::argb8888_t(level * ALPHA_STEP, color.r, color.g, color.b));
    };
    lgfx::effect_fill_alpha blends[LEVELS] = {faded(0), faded(1), faded(2), faded(SOLID)};
    Pixel area[MAX_SIZE * MAX_SIZE];
    g->readRect(left, top, columns, bottom - top, area);
    Pixel* to = area;
    for (int row = top - y; row < bottom - y; ++row) {
      const uint8_t* level = glyph + row * w + left - x;
      for (int i = 0; i < columns; ++i, ++to, ++level)
        if (*level) blends[*level](0, 0, *to);
    }
    g->pushImage(left, top, columns, bottom - top, area);
    return w;
  }
};

extern const JpFont font16, font24;
