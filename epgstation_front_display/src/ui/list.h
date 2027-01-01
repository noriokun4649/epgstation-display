#pragma once
// 指で送る一覧
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include "../font/font.h"
#include "../model/state.h"
#include "base.h"
#include "header.h"
#include "logo.h"
#include "scroll.h"
#include "view.h"

namespace ui {
// 一覧の1件
struct Row {
  std::shared_ptr<const Logo> logo;
  std::string when, station, name, badge;
  uint32_t nameColor = ON, badgeColor = MID;
};

struct ListLayout { int rows, y0, rowH, barH; };
inline ListLayout listLayout(bool portrait) {
  constexpr ListLayout WIDE = {.rows = 3, .y0 = 30, .rowH = 47, .barH = 136};
  constexpr ListLayout TALL = {.rows = 4, .y0 = 36, .rowH = 68, .barH = 256};
  if (portrait) return TALL;
  return WIDE;
}
// システム画面のディスクの一覧
inline ListLayout diskLayout(bool portrait) {
  constexpr ListLayout WIDE = {.rows = 3, .y0 = 32, .rowH = 32, .barH = 90};
  constexpr ListLayout TALL = {.rows = 3, .y0 = 38, .rowH = 58, .barH = 160};
  if (portrait) return TALL;
  return WIDE;
}
// 本体の情報の一覧
inline ListLayout infoLayout(bool portrait) {
  constexpr ListLayout WIDE = {.rows = 6, .y0 = 30, .rowH = 22, .barH = 128};
  constexpr ListLayout TALL = {.rows = 6, .y0 = 34, .rowH = 43, .barH = 250};
  if (portrait) return TALL;
  return WIDE;
}
// 画面ごとの、指で送る一覧の配置
inline ListLayout pageLayout(int page, bool portrait) {
  if (page == STATUS) return diskLayout(portrait);
  if (page == INFO) return infoLayout(portrait);
  return listLayout(portrait);
}
// 件数に合わせた一覧の位置
struct ListPos { int top, shift; };
inline ListPos listPos(const View& v, int n, int rows) {
  if (v.top >= n - rows) return {std::max(n - rows, 0), 0};
  return {v.top, v.shift};
}
// スクロール位置の表示。全件が収まるときは表示なし
inline void scrollBar(LGFX_Sprite& g, const ListLayout& l, const ListPos& pos, int n) {
  constexpr int BAR_RIGHT = 4, BAR_W = 2, MIN_KNOB = 4;
  if (n <= l.rows) return;
  const int x = g.width() - BAR_RIGHT, knobY = l.y0 + l.barH * (pos.top * l.rowH + pos.shift) / (n * l.rowH);
  g.fillRect(x, l.y0, BAR_W, l.barH, OFF);
  g.fillRect(x, knobY, BAR_W, std::max(l.barH * l.rows / n, MIN_KNOB), MID);
}
// 押された行の番号。なければ -1
inline int hitRow(const View& v, const ListLayout& l, int y, int n) {
  if (y < l.y0) return -1;
  if (y >= l.y0 + l.rows * l.rowH) return -1;
  const ListPos pos = listPos(v, n, l.rows);
  const int i = pos.top + (y - l.y0 + pos.shift) / l.rowH;
  if (i >= n) return -1;
  return i;
}
inline int hitList(const View& v, int y, int n, bool portrait) { return hitRow(v, listLayout(portrait), y, n); }

// 一覧画面。rowAt(番号) が1件分の内容
template <class RowAt>
void list(LGFX_Sprite& g, const View& v, const char* title, const std::string& right, int n, const char* empty,
          uint32_t ms, int scroll, RowAt rowAt) {
  constexpr int X = 8, NAME_DY = 20, STATION_DY = 40, GAP = 8;
  const bool T = tall(g);
  const int W = g.width();
  const ListLayout layout = listLayout(T);
  const int rows = layout.rows, y0 = layout.y0, rowH = layout.rowH;
  if (!n) {
    header(g, title, right);
    g.setTextDatum(lgfx::middle_center); g.setTextColor(ON);
    g.drawString(empty, W / 2, g.height() / 2);
    return;
  }
  const ListPos pos = listPos(v, n, rows);
  g.setFont(&font16);
  scrollBar(g, layout, pos, n);
  for (int i = 0; (i < rows || (i == rows && pos.shift > 0)) && pos.top + i < n; ++i) {
    const Row r = rowAt(pos.top + i);
    const int y = y0 + i * rowH - pos.shift, right = W - X;
    int left = X;
    if (r.logo && !T) {  // 横画面は行の左、縦画面は局名の左
      drawLogo(g, *r.logo, X, y, BG);
      left += LOGO_W + GAP;
    }
    int stationX = X, stationY = y + STATION_DY;
    if (r.logo && T) {
      drawSmallLogo(g, *r.logo, X, stationY, BG);
      stationX += SMALL_LOGO_W + GAP;
    }
    uint32_t stationColor = MID;
    g.setTextDatum(lgfx::top_left); g.setTextColor(AMBER);
    g.drawString(r.when.c_str(), left, y);
    if (!T) { stationX = left + g.textWidth(r.when.c_str()) + GAP; stationY = y; stationColor = AMBER; }
    int stationW = right - stationX;
    if (!r.badge.empty()) {
      g.setTextDatum(lgfx::top_right); g.setTextColor(r.badgeColor);
      g.drawString(r.badge.c_str(), right, stationY);
      stationW -= g.textWidth(r.badge.c_str()) + GAP;
    }
    constexpr int MIN_STATION_W = 32;  // 2文字分。これより狭ければ省略
    if (stationW >= MIN_STATION_W) row(g, r.station, stationX, stationY, stationW, TEXT_H, ms, stationColor, scroll);
    row(g, r.name, left, y + NAME_DY, right - left, TEXT_H, ms, r.nameColor, scroll);
  }
  // はみ出した行を隠した後で見出しを描画
  const int bottom = y0 + rows * rowH;
  g.fillRect(0, 0, W, y0, BG);
  g.fillRect(0, bottom, W, g.height() - bottom, BG);
  header(g, title, right);
}
}  // namespace ui
