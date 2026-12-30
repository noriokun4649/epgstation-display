#pragma once
// 予約、録画済み、放送中の一覧
#include <LovyanGFX.hpp>
#include <cstdint>
#include <ctime>
#include <string>
#include "../../model/state.h"
#include "../base.h"
#include "../format.h"
#include "../list.h"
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

inline void onAir(LGFX_Sprite& g, const View& v, const State& s, int64_t now, bool timeOk, uint32_t ms, int scroll) {
  list(g, v, "放送中", clockText(now, timeOk), s.onAir.size(), "番組情報を取得中…", ms, scroll, [&](int i) {
    const Program& p = s.onAir[i];
    Row r = programRow(p, false, tall(g));
    if (timeOk && p.end > now) r.badge = "残り" + std::to_string(minutes(p.end - now)) + "分";
    return r;
  });
}
}  // namespace ui
