#pragma once
// 時計と、画面中央の14セグメント文字
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include "base.h"
#include "format.h"
#include "seg14.h"

namespace ui {
// 前面の14セグメント文字の大きさ
constexpr int SEG_W = 24, SEG_H = 44, SEG_PITCH = 30;

// 時計の点滅。1秒ごと。文字の点灯中は消灯
inline uint32_t colonColor(int64_t now) { return colorIf((now & 1) || !seg14::glow.settled(), OFF, ON); }

// 時刻合わせでの数字送り。時計が飛んだときは近い向きへ、時刻が未定だったときは0時から
class ClockRoll {
  static constexpr int DAY = 24 * 60, HOUR = 60, JUMP = 2;  // 分。JUMPは、動かす最小のずれ
  static constexpr uint32_t ROLL_MS = 2500, MS_PER_MINUTE = 60000;
  int minute_ = 0, offset_ = 0;                  // 前回の時刻と、動き始めのずれ
  uint32_t seenAt_ = 0, startAt_ = 0;
  bool seen_ = false, rolling_ = false, blank_ = false;

  static int wrap(int minutes) { return ((minutes + DAY / 2) % DAY + DAY) % DAY - DAY / 2; }
  float rest(uint32_t ms) const { return 1 - ease(std::min((float)(ms - startAt_) / ROLL_MS, 1.f)); }

 public:
  bool active() const { return rolling_; }
  void reset() { *this = ClockRoll(); }
  // 時刻が未定の間の呼び出し
  void clear() { reset(); blank_ = true; }
  // 表示する時刻 (0時からの分)
  int minute(int64_t now, uint32_t ms) {
    const time_t seconds = (time_t)now;
    struct tm m;
    localtime_r(&seconds, &m);
    const int target = m.tm_hour * HOUR + m.tm_min;
    const int jump = wrap(target - minute_ - (int)((ms - seenAt_) / MS_PER_MINUTE));
    if (seen_ && std::abs(jump) >= JUMP) {
      int left = 0;
      if (rolling_) left = (int)std::lround(offset_ * rest(ms));
      offset_ = wrap(jump + left);
      startAt_ = ms;
      rolling_ = true;
    }
    if (blank_) {
      offset_ = target;
      startAt_ = ms;
      rolling_ = true;
      blank_ = false;
    }
    seen_ = true;
    minute_ = target;
    seenAt_ = ms;
    if (!rolling_) return target;
    if (ms - startAt_ >= ROLL_MS) { rolling_ = false; return target; }
    return ((target - (int)std::lround(offset_ * rest(ms))) % DAY + DAY) % DAY;
  }
};
inline ClockRoll clockRoll;

inline std::string clockDigits(int64_t now, bool valid, uint32_t ms) {
  constexpr size_t BUFFER = 8;
  constexpr int HOUR = 60;
  if (!valid) {
    clockRoll.clear();
    return "--:--";
  }
  const bool wasRolling = clockRoll.active();
  const int minute = clockRoll.minute(now, ms);
  seg14::glow.instant = wasRolling || clockRoll.active();  // 数字を送る間は、1文字ずつの点灯なし
  if (clockRoll.active()) moving = true;
  char b[BUFFER];
  snprintf(b, sizeof b, "%02d:%02d", minute / HOUR, minute % HOUR);
  return b;
}
constexpr int DIGITS = 2, MINUTE_AT = 3;  // "HH:MM" の時と分の桁数、分の位置

inline void clockSeg(LGFX_Sprite& g, int x, int y, int64_t now, bool valid, uint32_t ms) {
  constexpr int COLON_DX = 61, COLON = 5, UPPER_DY = 12, LOWER_DY = 28, MINUTE_DX = 72;
  const std::string t = clockDigits(now, valid, ms);
  seg14::text(g, x, y, SEG_W, SEG_H, SEG_PITCH, t.substr(0, DIGITS).c_str(), DIGITS, ON, OFF);
  const uint32_t c = colonColor(now);
  g.fillRect(x + COLON_DX, y + UPPER_DY, COLON, COLON, c);
  g.fillRect(x + COLON_DX, y + LOWER_DY, COLON, COLON, c);
  seg14::text(g, x + MINUTE_DX, y, SEG_W, SEG_H, SEG_PITCH, t.substr(MINUTE_AT).c_str(), DIGITS, ON, OFF);
  seg14::glow.instant = false;
}

// 画面中央の大きな14セグメント文字の大きさ
struct BigText {
  int w, h, pitch;
  constexpr int width(int n) const { return n * pitch - (pitch - w); }
};
inline BigText bigText(LGFX_Sprite& g) {
  constexpr BigText WIDE = {.w = 40, .h = 72, .pitch = 50}, TALL = {.w = 25, .h = 46, .pitch = 31};
  if (tall(g)) return TALL;
  return WIDE;
}

inline void message(LGFX_Sprite& g, const char* s) {
  const BigText c = bigText(g);
  const int n = strlen(s);
  g.fillScreen(BG);
  seg14::text(g, (g.width() - c.width(n)) / 2, (g.height() - c.h) / 2, c.w, c.h, c.pitch, s, n, ON, OFF);
}
}  // namespace ui
