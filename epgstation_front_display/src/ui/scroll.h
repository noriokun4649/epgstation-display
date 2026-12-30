#pragma once
// 流れる文字と、折り返しの文字
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "../model/settings.h"
#include "../service/text.h"
#include "base.h"

namespace ui {
constexpr int TEXT_H = 18;  // font16の1行の高さ

// 流れる文字ごとの、表示した時間。発熱を抑えるため、一定の回数で停止し、操作があれば最初から再開
class Scrolls {
  static constexpr int ITEMS = 16;
  static constexpr uint32_t LOOPS = 3, GAP_MS = 1000;  // GAP_MSより長く途切れた時間は対象外
  struct Item { int x = -1, y = -1; size_t text = 0; uint32_t shown = 0, seen = 0; };
  Item items_[ITEMS];

 public:
  static constexpr int NOT_SCROLLED = -1;
  int loops = NOT_SCROLLED;  // 最後に描いた流れる文字の、流し終えた回数

  void restart() { for (Item& i : items_) i = Item(); }
  // 1周の中での位置。止まっている間は0
  uint32_t position(const std::string& s, int x, int y, uint32_t ms, uint32_t loopMs) {
    const size_t text = std::hash<std::string>()(s);
    Item* i = std::find_if(items_, items_ + ITEMS, [&](const Item& o) { return o.x == x && o.y == y && o.text == text; });
    if (i == items_ + ITEMS) {
      i = std::min_element(items_, items_ + ITEMS, [](const Item& a, const Item& b) { return a.seen < b.seen; });
      *i = {x, y, text, 0, ms};
    }
    if (ms - i->seen < GAP_MS) i->shown += ms - i->seen;
    i->seen = ms;
    loops = i->shown / loopMs;
    if (i->shown >= loopMs * LOOPS) return 0;
    moving = true;
    return i->shown % loopMs;
  }
};
inline Scrolls scrolls;

// 前面の番組の自動切替。番組名を最後まで流し、最低SWITCH_MSの間表示した後に次へ
class FrontRotation {
  static constexpr uint32_t SWITCH_MS = 8000;
  size_t index_ = 0;
  uint32_t since_ = 0;
  int startLoops_ = Scrolls::NOT_SCROLLED;  // 表示を始めたときの、流し終えた回数
  bool started_ = false, read_ = false;

  void show(size_t index, uint32_t ms) {
    index_ = index;
    since_ = ms;
    startLoops_ = Scrolls::NOT_SCROLLED;
    started_ = true;
    read_ = false;
  }

 public:
  size_t pick(size_t total, uint32_t ms) {
    if (!started_ || index_ >= total) show(0, ms);
    else if (total > 1 && read_ && ms - since_ >= SWITCH_MS) show((index_ + 1) % total, ms);
    return index_;
  }
  // 番組名の描画後の呼び出し。movingは、まだ流れているかどうか
  void drawn(int loops, bool moving) {
    if (startLoops_ == Scrolls::NOT_SCROLLED || loops < startLoops_) startLoops_ = loops;  // 操作で最初から流れ直した場合を含む
    read_ = !moving || loops > startLoops_;
  }
};
inline FrontRotation frontRotation;

// 番組名の描画。流し終えたかを、ほかの流れる文字と分けて記録
template <class Draw> void drawTitle(Draw draw) {
  const bool others = moving;
  moving = false;
  scrolls.loops = Scrolls::NOT_SCROLLED;
  draw();
  frontRotation.drawn(scrolls.loops, moving);
  moving |= others;
}

// 幅に合わせた折り返し。maxLinesを超える分は、1行ずつ縦に送って表示
inline void wrapped(LGFX_Sprite& g, const std::string& s, int x, int y, int w, int lineH, int maxLines,
                    uint32_t ms, uint32_t color) {
  std::vector<std::string> lines(1);
  int used = 0;
  for (size_t i = 0; i < s.size();) {
    const size_t n = std::max(text::sequenceBytes(s[i]), 1);
    std::string ch = s.substr(i, n);
    i += n;
    int cw = g.textWidth(ch.c_str());
    if (used + cw > w) { lines.emplace_back(); used = 0; }
    if (!used && ch == " ") continue;
    lines.back() += ch;
    used += cw;
  }
  constexpr uint32_t STEP_MS = 1500, SLIDE_MS = 300;  // 1行あたりの時間と、そのうち動いている時間
  constexpr int HOLD_HEAD = 2, HOLD_TAIL = 3;         // 先頭と末尾で余分に止める回数
  const int extra = (int)lines.size() - maxLines;
  int top = 0, slide = 0;
  if (extra > 0) {
    const uint32_t at = scrolls.position(s, x, y, ms, (extra + HOLD_HEAD + HOLD_TAIL) * STEP_MS);
    const int step = at / STEP_MS;
    top = std::min(std::max(step - HOLD_HEAD, 0), extra);
    const uint32_t rest = STEP_MS - at % STEP_MS;  // 次の行までの残り時間
    if (step >= HOLD_HEAD && top < extra && rest < SLIDE_MS) slide = lineH * (SLIDE_MS - rest) / SLIDE_MS;
  }
  g.setTextDatum(lgfx::top_left);
  g.setTextColor(color);
  g.setClipRect(x, y, w, lineH * maxLines);
  for (int i = 0; i <= maxLines && top + i < (int)lines.size(); ++i)
    g.drawString(lines[top + i].c_str(), x, y + i * lineH - slide);
  g.clearClipRect();
}

// 1行の文字列。幅に収まらなければ横スクロール
inline void marquee(LGFX_Sprite& g, const std::string& s, int x, int y, int w, int h,
                    uint32_t ms, uint32_t color) {
  g.setTextColor(color);
  g.setTextDatum(lgfx::top_left);
  g.setClipRect(x, y, w, h);
  int tw = g.textWidth(s.c_str());
  if (tw <= w) {
    g.drawString(s.c_str(), x, y);
  } else {
    constexpr int GAP = 60;
    constexpr uint32_t HOLD_MS = 1500, MS_PER_PX = 22;
    const int loop = tw + GAP;
    const uint32_t t = scrolls.position(s, x, y, ms, HOLD_MS + loop * MS_PER_PX);
    int off = 0;
    if (t >= HOLD_MS) off = (t - HOLD_MS) / MS_PER_PX;
    g.drawString(s.c_str(), x - off, y);
    g.drawString(s.c_str(), x - off + loop, y);
  }
  g.clearClipRect();
}

inline bool scrollsVertically(LGFX_Sprite& g, int scroll) {
  if (scroll == SCROLL_AUTO) return tall(g);
  return scroll == SCROLL_VERTICAL;
}

// 一覧の1行。自動では向きによらず横スクロール
inline void row(LGFX_Sprite& g, const std::string& s, int x, int y, int w, int h, uint32_t ms, uint32_t color,
                int scroll) {
  if (scroll == SCROLL_VERTICAL) wrapped(g, s, x, y, w, h, 1, ms, color);
  else marquee(g, s, x, y, w, h, ms, color);
}
}  // namespace ui
