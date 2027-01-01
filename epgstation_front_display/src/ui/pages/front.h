#pragma once
// 前面
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cstdint>
#include <string>
#include "../../font/font.h"
#include "../../model/state.h"
#include "../bar.h"
#include "../base.h"
#include "../digits.h"
#include "../format.h"
#include "../front_layout.h"
#include "../intro.h"
#include "../logo.h"
#include "../marks.h"
#include "../scroll.h"
#include "../seg14.h"
#include "../tuner_look.h"
#include "../view.h"

namespace ui {
// 前面に出す番組。録画中と視聴中を合わせて順に切り替え、どちらもなければ次の予約
enum FrontKind { F_NONE, F_REC, F_WATCH, F_RESERVE };
struct FrontItem { FrontKind kind = F_NONE; const Program* program = nullptr; };

inline FrontItem frontItem(const View& v, const State& s, uint32_t ms) {
  const size_t recs = s.recs.size(), total = recs + s.watches.size();
  FrontItem f;
  if (total) {
    size_t i = frontRotation.pick(total, ms);
    if (v.item >= 0 && v.item < (int)total) i = v.item;
    f.kind = F_REC;
    if (i < recs) { f.program = &s.recs[i]; return f; }
    f.kind = F_WATCH;
    f.program = &s.watches[i - recs];
  } else if (!s.reserves.empty()) {
    f.kind = F_RESERVE;
    f.program = &s.reserves[0];
  }
  return f;
}

// 局ロゴの付いた番組名。横画面はロゴの右、縦画面はロゴの下
inline void logoTitle(LGFX_Sprite& g, const Program& p, const std::string& s, uint32_t ms, uint32_t color, int scroll) {
  constexpr int GAP = 8, LINE_H = 26, SMALL_LINE_H = 18, TALL_LINES = 2;
  constexpr Point WIDE = {8, 78}, TALL = {10, 158};
  constexpr int WIDE_Y = 83, RIGHT = 312, TALL_RIGHT = 162, STATION_Y = 167, TALL_Y = 199;
  const bool vertical = scrollsVertically(g, scroll);
  if (!tall(g)) {
    constexpr int X = WIDE.x + LOGO_W + GAP;
    drawLogo(g, *p.logo, WIDE.x, WIDE.y, BG);
    g.setFont(&font24);
    drawTitle([&] {
      if (vertical) wrapped(g, s, X, WIDE_Y, RIGHT - X, LINE_H, 1, ms, color);
      else marquee(g, s, X, WIDE_Y, RIGHT - X, LINE_H, ms, color);
    });
    return;
  }
  constexpr int STATION_X = TALL.x + LOGO_W + GAP;
  drawLogo(g, *p.logo, TALL.x, TALL.y, BG);
  g.setFont(&font16);
  marquee(g, p.station, STATION_X, STATION_Y, TALL_RIGHT - STATION_X, TEXT_H, ms, MID);
  drawTitle([&] {
    if (vertical) { wrapped(g, s, TALL.x, TALL_Y, TALL_RIGHT - TALL.x, SMALL_LINE_H, TALL_LINES, ms, color); return; }
    g.setFont(&font24);
    marquee(g, s, TALL.x, TALL_Y, TALL_RIGHT - TALL.x, LINE_H, ms, color);
  });
}

// 前面表示の番組名
inline void frontTitle(LGFX_Sprite& g, const std::string& s, uint32_t ms, uint32_t color, int scroll) {
  constexpr int X = 8, Y = 82, W = 304, LINE_H = 26;                                 // 横画面
  constexpr int TALL_X = 10, TALL_Y = 162, TALL_W = 152, TALL_LINE_H = 18, TALL_LINES = 4;  // 縦画面
  constexpr int TALL_MID_Y = TALL_Y + (TALL_LINE_H * TALL_LINES - LINE_H) / 2;
  const bool vertical = scrollsVertically(g, scroll);
  g.setFont(&font24);
  if (!tall(g)) {
    if (vertical) wrapped(g, s, X, Y, W, LINE_H, 1, ms, color);
    else marquee(g, s, X, Y, W, LINE_H, ms, color);
    return;
  }
  if (!vertical) { marquee(g, s, TALL_X, TALL_MID_Y, TALL_W, LINE_H, ms, color); return; }
  g.setFont(&font16);
  wrapped(g, s, TALL_X, TALL_Y, TALL_W, TALL_LINE_H, TALL_LINES, ms, color);
}

inline void indicators(LGFX_Sprite& g, const FrontLayout& l, const State& s, FrontKind shown, bool blink) {
  const auto lamp = [&g](Point p, const char* label, bool on, uint32_t color) { indicator(g, p.x, p.y, label, on, color); };
  const bool warn = s.conflicts > 0 || diskLow(s);
  // 接続のマークの点灯。準備が終わるまでと再接続中は点滅、すぐには戻らないときは消灯
  const auto linked = [&](bool ok, bool lost) {
    if (!s.loaded) return ok && blink;
    return ok || (!lost && blink);
  };
  int rssi = 0;  // 切断中は、Wi-Fiのマーク全体の点滅
  if (s.wifi) rssi = s.rssi;
  std::string count;
  if (s.recs.size() > 1) count = "x" + std::to_string(s.recs.size());
  lamp(l.rec, "●録画", !s.recs.empty(), RED);
  lamp(l.recCount, count.c_str(), true, RED);
  lamp(l.watch, "視聴", !s.watches.empty(), ON);
  lamp(l.reserve, "予約", !s.reserves.empty(), AMBER);
  // 下に出している番組の種類の下線
  constexpr int LINE_DY = 17, LINE_H = 2, REC_W = 48, LABEL_W = 32;
  if (s.loaded && s.epgOk) {
    if (shown == F_REC) g.fillRect(l.rec.x, l.rec.y + LINE_DY, REC_W, LINE_H, RED);
    if (shown == F_WATCH) g.fillRect(l.watch.x, l.watch.y + LINE_DY, LABEL_W, LINE_H, ON);
    if (shown == F_RESERVE) g.fillRect(l.reserve.x, l.reserve.y + LINE_DY, LABEL_W, LINE_H, AMBER);
  }
  lamp(l.encode, "変換", s.encoding > 0, ON);
  lamp(l.warn, "警告", warn && blink, RED);
  tvMark(g, l.epg.x, l.epg.y, linked(s.epgOk, s.epgLost));
  wifiMark(g, l.wifi.x, l.wifi.y, linked(s.wifi, s.wifiLost), rssi);
  if (s.card != CARD_UNKNOWN) cardMark(g, l.card.x, l.card.y, s.card == CARD_READY);
}

struct Title { std::string text; uint32_t color = MID; };
inline Title frontText(const FrontItem& item) {
  const Program* p = item.program;
  if (!p) return {"予約はありません"};
  if (item.kind == F_RESERVE) return {hhmm(p->start) + " " + p->name};
  return {programTitle(*p), ON};
}

// 番組の開始までの時間
inline std::string untilStart(int64_t seconds) {
  constexpr int64_t MAX_MINUTES = 100, HOUR = 60;  // MAX_MINUTES以上は時間で表示
  const int64_t m = std::max<int64_t>(minutes(seconds), 0);
  if (m < MAX_MINUTES) return "あと" + std::to_string(m) + "分";
  return "あと" + std::to_string(m / HOUR) + "時間";
}

// 接続の進み具合。待っている間は、次の段階までのバーに走る光
inline void linkProgress(LGFX_Sprite& g, const FrontLayout& l, float progress, uint32_t ms) {
  constexpr int FULL = 100;
  const bool failed = frontIntro.failed(), complete = progress >= 1;
  std::string state = "LINKING";
  uint32_t color = AMBER;
  if (complete) { state = "ONLINE"; color = ON; }
  if (failed) { state = "ERROR"; color = RED; }
  const float shown = barMotion.value(FRONT_BAR, progress, ms);
  if (!failed && !complete)
    scanBar(g, l.bar.x, l.bar.y, l.barW, FRONT_BAR_H, shown, progress + 1.f / FrontIntro::UNITS, AMBER, ms);
  const std::string text = state + " " + std::to_string((int)std::lround(shown * FULL)) + "%";
  dotText(g, text, l.right.x - DOT_W * (int)text.size(), l.right.y, color, DOT_TALL);
}

inline void frontProgress(LGFX_Sprite& g, const FrontLayout& l, const FrontItem& item, const State& s, int64_t now,
                          bool timeOk, uint32_t ms) {
  const Program* p = item.program;
  const bool onAir = item.kind == F_REC || item.kind == F_WATCH;
  float progress = 0;
  std::string right;
  if (onAir && timeOk && p->end > p->start) {
    progress = std::min(std::max((float)(now - p->start) / (p->end - p->start), 0.f), 1.f);
    const int64_t left = p->end - now;
    if (left > 0) right = "残り" + std::to_string(minutes(left)) + "分";
    else if (item.kind == F_REC) right = "延長中";
  } else if (item.kind == F_RESERVE && timeOk) {
    right = untilStart(p->start - now);
  }
  uint32_t color = colorIf(item.kind == F_REC, RED, ON);
  const bool linking = FrontIntro::linking(s);
  if (linking) {  // 接続の進み具合
    const int done = FrontIntro::stageOf(s);
    progress = (float)done / FrontIntro::UNITS;
    color = colorIf(frontIntro.failed(), RED, ON);
  }
  growingBar(g, FRONT_BAR, l.bar.x, l.bar.y, l.barW, FRONT_BAR_H, progress, color, ms);
  if (linking) { linkProgress(g, l, progress, ms); return; }
  g.setTextDatum(lgfx::top_right);
  g.setTextColor(ON);
  g.drawString(right.c_str(), l.right.x, l.right.y);
  if (!tall(g) || !p || !p->end) return;
  constexpr int EDGE_X = 10, SUFFIX_X = 54;
  g.setTextDatum(lgfx::top_left);
  g.setTextColor(MID);
  std::string edge = hhmm(p->start);
  const char* suffix = "から";
  if (onAir) { edge = hhmm(p->end); suffix = "まで"; }
  g.drawString(edge.c_str(), EDGE_X, l.right.y);
  g.drawString(suffix, SUFFIX_X, l.right.y);
}

// 前面のチューナーの番号。配色はチューナー画面と共通。故障は警告マーク
inline void frontTuners(LGFX_Sprite& g, const FrontLayout& l, const State& s) {
  constexpr int MAX_TUNERS = 8, PITCH = 24, GAP = 4, X = 16, H = 18, RADIUS = 3, LABEL_DX = -4;
  constexpr int TALL_FIT = 6, NARROW_PITCH = 19;  // 縦画面でTALL_FITを超えるときは間隔を縮小
  const int count = std::min<int>(s.tuners.size(), MAX_TUNERS);
  int pitch = PITCH;
  if (tall(g) && count > TALL_FIT) pitch = NARROW_PITCH;
  int x = X;
  if (tall(g)) x = (g.width() - (count * pitch - GAP)) / 2;
  const int w = pitch - GAP;
  g.setTextDatum(lgfx::top_left);
  for (int i = 0; i < count; ++i, x += pitch) {
    const Tuner& t = s.tuners[i];
    if (t.fault) {
      warningMark(g, x + w / 2, l.tunerY + 1, RED);
      continue;
    }
    const uint32_t color = tunerLook(t).color;
    if (t.busy) g.fillRoundRect(x, l.tunerY, w, H, RADIUS, color);
    else g.drawRoundRect(x, l.tunerY, w, H, RADIUS, color);
    g.setTextColor(colorIf(t.busy, BG, MID));
    g.drawString(std::to_string(i + 1).c_str(), x + w / 2 + LABEL_DX, l.tunerY + 1);
  }
}

inline void front(LGFX_Sprite& g, const View& v, const State& s, int64_t now, bool timeOk, uint32_t ms,
                  int scroll) {
  constexpr int CHANNEL_CELLS = 5;
  constexpr uint32_t DISK_MS = 6000;  // 表示するディスクの切り替え間隔
  const FrontLayout& l = frontLayout(tall(g));
  const FrontItem item = frontItem(v, s, ms);
  const bool blink = !(now & 1);  // 点滅はすべて時計のコロンと同期
  const bool onAir = item.kind == F_REC || item.kind == F_WATCH;
  const bool linking = FrontIntro::linking(s);
  indicators(g, l, s, item.kind, blink);
  if (linking) frontIntro.advance(s, now, timeOk, ms);
  const bool failed = linking && frontIntro.failed();

  const char* big = "READY";
  if (onAir) big = item.program->ch.c_str();
  else if (linking) big = "WAIT";
  if (s.offline) big = "WAIT";
  if (failed) big = "ERROR";  // 起動時の検査の異常と同じ表示
  seg14::text(g, l.channel.x, l.channel.y, SEG_W, SEG_H, l.channelPitch, big, CHANNEL_CELLS, colorIf(failed, RED, ON), OFF);
  clockSeg(g, l.clock.x, l.clock.y, now, timeOk, ms);

  if (linking) {
    frontIntro.connect(g, ms);
    g.setFont(&font16);
    frontProgress(g, l, item, s, now, timeOk, ms);
    return;
  }
  const Title title = frontText(item);
  if (item.program && item.program->logo) logoTitle(g, *item.program, title.text, ms, title.color, scroll);
  else drawTitle([&] { frontTitle(g, title.text, ms, title.color, scroll); });
  g.setFont(&font16);
  frontProgress(g, l, item, s, now, timeOk, ms);
  frontTuners(g, l, s);
  if (!s.disks.empty()) {
    const Disk& d = s.disks[(ms / DISK_MS) % s.disks.size()];
    g.setTextDatum(lgfx::top_right);
    if (tall(g)) g.setTextDatum(lgfx::top_center);
    g.setTextColor(colorIf(d.avail < s.diskWarnBytes, RED, ON));
    g.drawString(("空き " + size(d.avail)).c_str(), l.disk.x, l.disk.y);
  }
  frontIntro.reveal(g, ms);
}
}  // namespace ui
