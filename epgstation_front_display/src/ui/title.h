#pragma once
// 見出しの文字の移動と入れ替え
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cstring>
#include <string>
#include "base.h"
#include "digits.h"
#include "seg14.h"

namespace ui {
// 見出しの位置と、1文字の大きさ
struct TitlePlace { int x, y, w, h, pitch; };

// 今出ている見出し。文字が空なら、表示なし
struct TitleStart { std::string text; TitlePlace place; };

// 画面の中央に大きく出す文字の位置
inline TitlePlace centerPlace(LGFX_Sprite& g, int cells) {
  const BigText c = bigText(g);
  return {(g.width() - c.width(cells)) / 2, (g.height() - c.h) / 2, c.w, c.h, c.pitch};
}

// fromからtoへの移動 (progress: 0〜1)
inline void moveTitle(LGFX_Sprite& g, const char* s, const TitlePlace& from, const TitlePlace& to, float progress) {
  const float rate = ease(progress);
  const auto between = [&](float a, float b) { return a + (b - a) * rate; };
  const float x = between(from.x, to.x), y = between(from.y, to.y);
  for (int i = 0; s[i]; ++i)
    seg14::draw(g, x + i * between(from.pitch, to.pitch), y, between(from.w, to.w), between(from.h, to.h), s[i], ON, OFF);
}

// 中央の大きな文字から見出しへの移動 (progress: 0〜1)
inline void movingTitle(LGFX_Sprite& g, const char* s, const TitlePlace& to, float progress) {
  moveTitle(g, s, centerPlace(g, strlen(s)), to, progress);
}

// 見出しの文字数に合わせた空白の追加
constexpr size_t TITLE_CELLS = 5;
inline std::string titleCells(std::string text) {
  text.resize(TITLE_CELLS, ' ');
  return text;
}

// 1文字ずつ入れ替える途中の見出し (progress: 0〜1)
inline std::string turnedTitle(const std::string& from, const std::string& to, float progress) {
  const size_t count = std::min((size_t)(progress * TITLE_CELLS) + 1, TITLE_CELLS);
  return titleCells(to).substr(0, count) + titleCells(from).substr(count);
}
}  // namespace ui
