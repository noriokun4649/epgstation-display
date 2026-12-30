#pragma once
// 日本語フォント (BIZ UDゴシック、4階調)。データは font_data.cpp (自動生成)
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cstdint>

class JpFont : public lgfx::IFont {
  static constexpr int MAX_SIZE = 24, LEVELS = 4, SOLID = LEVELS - 1, ALPHA_STEP = 85;
  static constexpr uint8_t TOP_BIT = 0x80;
  static constexpr uint16_t MISSING = 0x3013;  // 〓
  const uint16_t* codes_;
  const uint32_t* offsets_;
  const uint8_t* ranks_;  // 左・上・右上の画素ごとの、出やすい値の順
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
  void decode(int index, int w, uint8_t* out) const {
    const uint8_t* p = bits_ + offsets_[index];
    uint8_t mask = TOP_BIT;
    const auto next = [&] {
      const bool on = *p & mask;
      mask >>= 1;
      if (!mask) { mask = TOP_BIT; ++p; }
      return on;
    };
    for (int y = 0; y < size_; ++y) {
      for (int x = 0; x < w; ++x, ++out) {
        int left = 0, up = 0, right = 0;
        if (x) left = out[-1];
        if (y) {
          up = out[-w];
          if (x < w - 1) right = out[1 - w];
        }
        int rank = 0;
        while (rank < SOLID && next()) ++rank;
        *out = ranks_[((left * LEVELS + up) * LEVELS + right) * LEVELS + rank];
      }
    }
  }

 public:
  constexpr JpFont(const uint16_t* codes, const uint32_t* offsets, const uint8_t* ranks, const uint8_t* bits,
                   int count, int size, int baseline)
      : codes_(codes), offsets_(offsets), ranks_(ranks), bits_(bits), count_(count), size_(size), baseline_(baseline) {}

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
    uint8_t pixels[MAX_SIZE * MAX_SIZE];
    decode(index, w, pixels);
    const uint32_t color = style->fore_rgb888;
    g->startWrite();
    for (int row = 0; row < size_; ++row) {
      const uint8_t* line = pixels + row * w;
      for (int from = 0, to; from < w; from = to) {
        const int level = line[from];
        to = from + 1;
        while (to < w && line[to] == level) ++to;
        if (level == SOLID) g->writeFillRect(x + from, y + row, to - from, 1, color);
        else if (level) g->fillRectAlpha(x + from, y + row, to - from, 1, level * ALPHA_STEP, color);
      }
    }
    g->endWrite();
    return w;
  }
};

extern const JpFont font16, font24;
