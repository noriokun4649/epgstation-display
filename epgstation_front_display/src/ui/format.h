#pragma once
// 時刻と数値の表示用の変換
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>
#include "../model/state.h"

namespace ui {
constexpr int64_t MINUTE = 60;

inline std::string hhmm(int64_t t) {
  constexpr size_t BUFFER = 8;
  const time_t seconds = (time_t)t;
  struct tm m;
  localtime_r(&seconds, &m);
  char b[BUFFER];
  snprintf(b, sizeof b, "%02d:%02d", m.tm_hour, m.tm_min);
  return b;
}
inline std::string size(int64_t bytes) {
  constexpr int64_t GB = 1000000000LL, TB = 1000 * GB;
  constexpr size_t BUFFER = 16;
  char b[BUFFER];
  if (bytes >= TB) snprintf(b, sizeof b, "%.1fTB", (double)bytes / TB);
  else snprintf(b, sizeof b, "%dGB", (int)(bytes / GB));
  return b;
}
// カードに書かれた容量に近い表示
inline std::string cardSize(int64_t bytes) {
  constexpr int64_t GIGA = 1000000000;
  return std::to_string((bytes + GIGA / 2) / GIGA) + "GB";
}
// 端数を切り上げた分
inline int64_t minutes(int64_t seconds) { return (seconds + MINUTE - 1) / MINUTE; }

inline std::string programTitle(const Program& p) {
  if (p.name.empty()) return p.station;
  return p.name + "  " + p.station;
}

inline const char* weekday(const struct tm& m) {
  static const char* const NAMES[] = {"日", "月", "火", "水", "木", "金", "土"};
  return NAMES[m.tm_wday];
}

inline std::string clockText(int64_t now, bool timeOk) {
  if (!timeOk) return "";
  return hhmm(now);
}
}  // namespace ui
