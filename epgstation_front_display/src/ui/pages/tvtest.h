#pragma once
// TVTestの操作画面
#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>
#include <vector>
#include "../../font/font.h"
#include "../../model/state.h"
#include "../../service/tvtest.h"
#include "../base.h"
#include "../header.h"
#include "../scroll.h"

namespace ui {
// TVTestの操作画面のボタン
struct TvButton { const char* label; int command; };
constexpr int TV_LIST = -1, TV_NONE = -2;  // 番組一覧、ボタン以外
constexpr int TV_BUTTONS = 6;
inline TvButton tvButton(int i, bool portrait) {
  static constexpr TvButton WIDE[TV_BUTTONS] = {{"◀ CH", tvtest::PREV}, {"CH ▶", tvtest::NEXT}, {"番組一覧", TV_LIST},
    {"音量 －", tvtest::VOLUME_DOWN}, {"音量 ＋", tvtest::VOLUME_UP}, {"消音", tvtest::MUTE}};
  static constexpr TvButton TALL[TV_BUTTONS] = {{"◀ CH", tvtest::PREV}, {"CH ▶", tvtest::NEXT},
    {"音量 －", tvtest::VOLUME_DOWN}, {"音量 ＋", tvtest::VOLUME_UP}, {"消音", tvtest::MUTE}, {"番組一覧", TV_LIST}};
  if (portrait) return TALL[i];
  return WIDE[i];
}
inline Rect tvRect(int i, bool portrait) {
  struct Grid { int columns, x, y, dx, dy, w, h; };
  constexpr Grid WIDE = {.columns = 3, .x = 8, .y = 78, .dx = 103, .dy = 46, .w = 98, .h = 42};
  constexpr Grid TALL = {.columns = 2, .x = 8, .y = 116, .dx = 80, .dy = 66, .w = 76, .h = 60};
  Grid c = WIDE;
  if (portrait) c = TALL;
  return {c.x + i % c.columns * c.dx, c.y + i / c.columns * c.dy, c.w, c.h};
}
inline int hitTv(int x, int y, bool portrait) {
  for (int i = 0; i < TV_BUTTONS; ++i) if (tvRect(i, portrait).has(x, y)) return tvButton(i, portrait).command;
  return TV_NONE;
}

// 消音のボタン。下の段に今の音量
inline void muteButton(LGFX_Sprite& g, const Rect& r, const char* label, const TvState& tv) {
  constexpr int RADIUS = 8, DY = 9;
  const int x = r.x + r.w / 2, y = r.y + r.h / 2;
  std::string value = "音量 " + std::to_string(tv.volume);
  if (tv.mute) value = "消音中";
  g.drawRoundRect(r.x, r.y, r.w, r.h, RADIUS, colorIf(tv.mute, AMBER, ON));
  g.setTextColor(ON);
  g.drawString(label, x, y - DY);
  g.setTextColor(colorIf(tv.mute, AMBER, MID));
  g.drawString(value.c_str(), x, y + DY);
}

inline void tv(LGFX_Sprite& g, const State& s, const std::string& clock, uint32_t ms) {
  constexpr int X = 8, RADIUS = 8, NAME_Y = 28, TEXT_Y = 56, NAME_H = 26, TALL_LINES = 3;
  const bool T = tall(g);
  const int w = g.width() - X * 2;
  header(g, "TVTest", clock);
  std::string name = s.tv.name, text = s.tv.error;
  uint32_t color = RED;
  if (!s.tv.enabled) { name = "未設定"; text = "ブラウザの設定でTVTestを登録してください"; color = MID; }
  else if (text.empty()) {
    color = ON;
    if (!s.tv.ok) text = "接続中…";
    const auto find = [&](const std::vector<Program>& programs) {
      for (const Program& p : programs) if (s.tv.channelId && p.channelId == s.tv.channelId) text = p.name;
    };
    for (const std::vector<Program>& programs : s.onAir) find(programs);
    find(s.watches);
  }
  g.setFont(&font24);
  marquee(g, name, X, NAME_Y, w, NAME_H, ms, ON);
  g.setFont(&font16);
  if (T) wrapped(g, text, X, TEXT_Y, w, TEXT_H, TALL_LINES, ms, color);
  else marquee(g, text, X, TEXT_Y, w, TEXT_H, ms, color);
  uint32_t buttonColor = ON;
  if (!s.tv.enabled) buttonColor = OFF;
  g.setTextDatum(lgfx::middle_center);
  for (int i = 0; i < TV_BUTTONS; ++i) {
    const Rect r = tvRect(i, T);
    const TvButton b = tvButton(i, T);
    if (b.command == tvtest::MUTE && s.tv.ok) { muteButton(g, r, b.label, s.tv); continue; }
    g.setTextColor(buttonColor);
    g.drawRoundRect(r.x, r.y, r.w, r.h, RADIUS, buttonColor);
    g.drawString(b.label, r.x + r.w / 2, r.y + r.h / 2);
  }
}
}  // namespace ui
