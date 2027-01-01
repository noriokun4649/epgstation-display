#pragma once
// 起動時の検査、接続、アップデートで共通の、角を落とした枠とドット文字
#include <LovyanGFX.hpp>
#include <algorithm>
#include <string>
#include <vector>
#include "base.h"

namespace ui {
constexpr int DOT_W = 6, DOT_H = 8;  // ドット文字1文字の大きさ
constexpr int DOT_TALL = 2;          // 縦長にするときの倍率

// 1項目の状態
enum BootState { BOOT_HIDDEN, BOOT_WAIT, BOOT_RUN, BOOT_OK, BOOT_NONE, BOOT_ERROR };
struct BootItem { std::string name, result; BootState state = BOOT_HIDDEN; };

// 英数字だけのドット文字。heightは縦の倍率
inline void dotText(LGFX_Sprite& g, const std::string& s, int x, int y, uint32_t color, int height = 1) {
  g.setFont(&fonts::Font0);
  g.setTextDatum(lgfx::top_left);
  g.setTextSize(1, height);
  g.setTextColor(color);
  g.drawString(s.c_str(), x, y);
  g.setTextSize(1);
}

// 英数字以外を置き換えた文字列。ドット文字にない文字の対策
inline std::string dotAscii(const std::string& text) {
  constexpr unsigned char FIRST = 0x20, LAST = 0x7E, TRAIL_MASK = 0xC0, TRAIL = 0x80;
  std::string out;
  for (unsigned char c : text) {
    if (c >= FIRST && c <= LAST) out += c;
    else if ((c & TRAIL_MASK) != TRAIL) out += '?';
  }
  return out;
}

// 端末風のログ。入りきらない古い行は省略し、最後の行だけ1文字ずつ表示。sinceは最後の行を追加した時刻
struct DotLog { std::vector<std::string> lines; uint32_t since = 0; };
inline void dotLog(LGFX_Sprite& g, const Rect& r, const DotLog& log, uint32_t ms) {
  constexpr int LINE = DOT_H + 2;
  constexpr uint32_t TYPE_MS = 11;
  const int count = log.lines.size(), first = std::max(count - r.h / LINE, 0);
  for (int i = first; i < count; ++i) {
    std::string line = log.lines[i];
    const bool last = i == count - 1;
    if (last) line = line.substr(0, (ms - log.since) / TYPE_MS) + "_";
    dotText(g, line, r.x, r.y + (i - first) * LINE, colorIf(last, ON, MID));
  }
}

// 左上と右下の角を落とした枠
inline void unitFrame(LGFX_Sprite& g, const Rect& r, uint32_t color, bool filled) {
  constexpr int CUT = 6;
  const int right = r.x + r.w - 1, bottom = r.y + r.h - 1;
  if (filled) {
    g.fillRect(r.x, r.y, r.w, r.h, color);
    g.fillTriangle(r.x, r.y, r.x + CUT, r.y, r.x, r.y + CUT, BG);
    g.fillTriangle(right, bottom, right - CUT, bottom, right, bottom - CUT, BG);
    return;
  }
  g.drawFastHLine(r.x + CUT, r.y, r.w - CUT, color);
  g.drawFastHLine(r.x, bottom, r.w - CUT, color);
  g.drawFastVLine(r.x, r.y + CUT, r.h - CUT, color);
  g.drawFastVLine(right, r.y, r.h - CUT, color);
  g.drawLine(r.x, r.y + CUT, r.x + CUT, r.y, color);
  g.drawLine(right - CUT, bottom, right, bottom - CUT, color);
}

// 状態に応じた枠。待機は暗い枠、実行中は橙で走査、完了と異常は塗りつぶし。戻り値は文字の色
inline uint32_t unitBody(LGFX_Sprite& g, const Rect& r, BootState state, uint32_t ms) {
  constexpr uint32_t SWEEP_MS = 900;
  constexpr int SWEEP_W = 14, SWEEP_H = 2, SWEEP_BOTTOM = 3;
  uint32_t color = OFF, text = MID;
  if (state == BOOT_RUN) color = text = AMBER;
  if (state == BOOT_NONE) color = MID;
  if (state == BOOT_OK) color = ON;
  if (state == BOOT_ERROR) color = RED;
  const bool filled = state == BOOT_OK || state == BOOT_ERROR;
  if (filled) text = BG;
  unitFrame(g, r, color, filled);
  if (state == BOOT_RUN) {
    const int x = r.x + (r.w - SWEEP_W) * (ms % SWEEP_MS) / SWEEP_MS;
    g.fillRect(x, r.y + r.h - SWEEP_BOTTOM, SWEEP_W, SWEEP_H, AMBER);
  }
  return text;
}

// 閉じる動き (progress: 0〜1)。上下から潰れて光る線になり、中央へ縮んで消滅
inline void closeUnit(LGFX_Sprite& g, const Rect& r, uint32_t color, float progress) {
  constexpr int LINE_H = 2;
  constexpr float HALF = 0.5f;
  if (progress >= 1) return;
  int w = r.w, h = LINE_H;
  if (progress < HALF) {
    h = std::max((int)(r.h * (1 - ease(progress / HALF))), LINE_H);
  } else {
    w = r.w * (1 - ease((progress - HALF) / HALF));
    color = WHITE;
  }
  g.fillRect(r.x + (r.w - w) / 2, r.y + (r.h - h) / 2, w, h, color);
}

// 開く動き (progress: 0〜1)。中央から伸びた光る線が、上下に広がって枠になる動き
inline void openUnit(LGFX_Sprite& g, const Rect& r, float progress, uint32_t color = ON) {
  constexpr int LINE_H = 2;
  constexpr float HALF = 0.5f;
  if (progress <= 0) return;
  if (progress < HALF) {
    const int w = r.w * ease(progress / HALF);
    g.fillRect(r.x + (r.w - w) / 2, r.y + (r.h - LINE_H) / 2, w, LINE_H, WHITE);
    return;
  }
  const int h = std::max((int)(r.h * ease((progress - HALF) / HALF)), LINE_H);
  g.drawRect(r.x, r.y + (r.h - h) / 2, r.w, h, color);
}

// 名前と結果を1行で出す項目
inline void unitRow(LGFX_Sprite& g, const Rect& r, const BootItem& item, uint32_t ms) {
  constexpr int PAD_X = 8;
  if (item.state == BOOT_HIDDEN) return;
  const uint32_t text = unitBody(g, r, item.state, ms);
  const int y = r.y + (r.h - DOT_H * DOT_TALL) / 2 + 1;
  dotText(g, item.name, r.x + PAD_X, y, text, DOT_TALL);
  dotText(g, item.result, r.x + r.w - PAD_X - DOT_W * item.result.size(), y, text, DOT_TALL);
}
}  // namespace ui
