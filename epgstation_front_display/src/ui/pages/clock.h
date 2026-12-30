#pragma once
// 時計画面
#include <LovyanGFX.hpp>
#include <cstdint>
#include <ctime>
#include <string>
#include "../../font/font.h"
#include "../../model/state.h"
#include "../base.h"
#include "../digits.h"
#include "../format.h"
#include "../scroll.h"
#include "../seg14.h"

namespace ui {
// 大きな時計。下に日付と、録画中または次の予約
inline void clock(LGFX_Sprite& g, const State& s, int64_t now, bool timeOk, uint32_t ms) {
  const time_t t = (time_t)now; struct tm m; localtime_r(&t, &m);
  std::string date;
  if (timeOk) date = std::to_string(m.tm_mon + 1) + "月" + std::to_string(m.tm_mday) + "日(" + weekday(m) + ")";
  const std::string digits = clockDigits(now, timeOk, ms);
  const std::string hour = digits.substr(0, DIGITS), minute = digits.substr(MINUTE_AT);
  std::string info;
  uint32_t color = MID;
  if (!s.recs.empty()) { info = "●録画 " + s.recs[0].name; color = RED; }
  else if (!s.reserves.empty()) info = "次 " + hhmm(s.reserves[0].start) + " " + s.reserves[0].name;
  g.setFont(&font24);
  g.setTextColor(ON);
  g.setTextDatum(lgfx::top_center);
  if (tall(g)) {
    constexpr int X = 22, HOUR_Y = 24, MINUTE_Y = 136, W = 60, H = 100, PITCH = 68;
    constexpr int DATE_Y = 248, INFO_X = 14, INFO_Y = 282, INFO_W = 144;
    seg14::text(g, X, HOUR_Y, W, H, PITCH, hour.c_str(), DIGITS, ON, OFF);
    seg14::text(g, X, MINUTE_Y, W, H, PITCH, minute.c_str(), DIGITS, ON, OFF);
    seg14::glow.instant = false;
    g.drawString(date.c_str(), g.width() / 2, DATE_Y);
    g.setFont(&font16);
    marquee(g, info, INFO_X, INFO_Y, INFO_W, TEXT_H, ms, color);
    return;
  }
  constexpr int X = 18, MINUTE_X = 184, Y = 14, W = 54, H = 88, PITCH = 64, COLON_X = 156, COLON = 8;
  constexpr int DATE_Y = 112, INFO_X = 24, INFO_Y = 144, INFO_W = 272;
  constexpr int THIRD = H / 3;  // コロンの点は上下3分の1の位置
  seg14::text(g, X, Y, W, H, PITCH, hour.c_str(), DIGITS, ON, OFF);
  seg14::text(g, MINUTE_X, Y, W, H, PITCH, minute.c_str(), DIGITS, ON, OFF);
  seg14::glow.instant = false;
  const uint32_t colon = colonColor(now);
  g.fillRect(COLON_X, Y + THIRD - COLON / 2, COLON, COLON, colon);
  g.fillRect(COLON_X, Y + THIRD * 2 - COLON / 2, COLON, COLON, colon);
  g.drawString(date.c_str(), g.width() / 2, DATE_Y);
  g.setFont(&font16);
  marquee(g, info, INFO_X, INFO_Y, INFO_W, TEXT_H, ms, color);
}
}  // namespace ui
