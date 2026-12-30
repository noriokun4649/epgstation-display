#pragma once
// HTTPの応答のDate ("Wed, 30 Dec 2026 10:00:00 GMT") の読み取り (通信には依存なし)
#include <cstdint>
#include <cstdio>
#include <cstring>

// UNIX時刻 (秒)。読み取れなければ0
inline int64_t parseHttpDate(const char* text) {
  constexpr int FIELDS = 6, MONTH_CHARS = 3, MONTHS = 12, MAX_DAY = 31, MIN_YEAR = 1970, MAX_YEAR = 9999;
  constexpr int64_t DAY = 86400, HOUR = 3600, MINUTE = 60;
  static const char NAMES[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  static constexpr int BEFORE[MONTHS] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};  // 各月までの日数
  int day, year, hour, minute, second;
  char name[MONTH_CHARS + 1] = "";
  if (sscanf(text, "%*3s, %2d %3s %4d %2d:%2d:%2d GMT", &day, name, &year, &hour, &minute, &second) != FIELDS) return 0;
  const char* found = strstr(NAMES, name);
  if (strlen(name) != MONTH_CHARS || !found || (found - NAMES) % MONTH_CHARS) return 0;
  if (day < 1 || day > MAX_DAY || year < MIN_YEAR || year > MAX_YEAR) return 0;
  if (hour < 0 || hour >= DAY / HOUR || minute < 0 || minute >= MINUTE || second < 0 || second > MINUTE) return 0;
  const int month = (found - NAMES) / MONTH_CHARS;
  // うるう年の2月29日の数。1月と2月は前の年までの分
  constexpr int FEBRUARY = 1, YEAR_DAYS = 365, LEAP = 4, CENTURY = 100, ERA = 400;
  int last = year;
  if (month <= FEBRUARY) --last;
  const auto leaps = [](int y) { return y / LEAP - y / CENTURY + y / ERA; };
  const int64_t days = (int64_t)(year - MIN_YEAR) * YEAR_DAYS + leaps(last) - leaps(MIN_YEAR - 1) + BEFORE[month] + day - 1;
  return days * DAY + hour * HOUR + minute * MINUTE + second;
}
