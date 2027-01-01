#pragma once
// 予約、録画済み、放送中の一覧
#include <LovyanGFX.hpp>
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>
#include "../../model/state.h"
#include "../base.h"
#include "../format.h"
#include "../list.h"
#include "../tabs.h"
#include "../view.h"

namespace ui {
inline Row programRow(const Program& p, bool date, bool narrow) {
  Row r;
  if (date) {
    const time_t t = (time_t)p.start; struct tm m; localtime_r(&t, &m);
    r.when = std::to_string(m.tm_mon + 1) + "/" + std::to_string(m.tm_mday);
    if (!narrow) r.when += std::string("(") + weekday(m) + ")";
    r.when += " ";
  }
  r.when += hhmm(p.start) + "-" + hhmm(p.end);
  r.logo = p.logo;
  r.station = p.station;
  r.name = p.name;
  return r;
}

inline void setDropBadge(Row& r, int64_t drops) {
  if (drops < 0) return;
  r.badge = "ドロップ" + std::to_string(drops);
  if (drops > 0) r.badgeColor = RED;
}

inline void reserves(LGFX_Sprite& g, const View& v, const State& s, int64_t now, bool timeOk, uint32_t ms,
                     int scroll) {
  const char* title = "これからの予約";
  if (tall(g)) title = "予約一覧";
  list(g, v, title, clockText(now, timeOk), s.reserves.size(), "予約はありません", ms, scroll,
       [&](int i) { return programRow(s.reserves[i], true, tall(g)); });
}

inline void recorded(LGFX_Sprite& g, const View& v, const State& s, int64_t now, bool timeOk, uint32_t ms,
                     int scroll) {
  list(g, v, "録画済み", clockText(now, timeOk), s.recorded.size(), "録画はありません", ms, scroll, [&](int i) {
    const Program& p = s.recorded[i].program;
    Row r = programRow(p, true, tall(g) || p.logo);  // ロゴとドロップ数の分だけ幅が狭い一覧
    setDropBadge(r, s.recorded[i].drops);
    return r;
  });
}

// 放送の種類のタブ。縦画面は幅が狭いため、画面名と時計の代わりに表示。番組のない種類は選択不可
inline std::vector<Tab> bandTabs(const State& s, bool portrait) {
  static constexpr const char* NAMES[BAND_COUNT] = {"地上波", "BS", "CS"};
  constexpr Rect WIDE[BAND_COUNT] = {{74, 2, 64, 20}, {142, 2, 50, 20}, {196, 2, 50, 20}};
  constexpr Rect TALL[BAND_COUNT] = {{10, 4, 62, 20}, {74, 4, 43, 20}, {119, 4, 43, 20}};
  std::vector<Tab> tabs;
  for (int i = 0; i < BAND_COUNT; ++i) {
    Rect area = WIDE[i];
    if (portrait) area = TALL[i];
    tabs.push_back({area, NAMES[i], !s.onAir[i].empty()});
  }
  return tabs;
}

inline void onAir(LGFX_Sprite& g, const View& v, const State& s, int64_t now, bool timeOk, uint32_t ms, int scroll) {
  const int band = v.shownBand(s);
  const std::vector<Program>& programs = s.onAir[band];
  const char* title = "放送中";
  std::string right = clockText(now, timeOk);
  if (tall(g)) { title = ""; right = ""; }
  list(g, v, title, right, programs.size(), "番組情報を取得中…", ms, scroll, [&](int i) {
    const Program& p = programs[i];
    Row r = programRow(p, false, tall(g));
    if (timeOk && p.end > now) r.badge = "残り" + std::to_string(minutes(p.end - now)) + "分";
    return r;
  });
  drawTabs(g, bandTabs(s, tall(g)), band);
}
}  // namespace ui
