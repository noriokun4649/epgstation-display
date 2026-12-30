#pragma once
// 起動後の接続の演出。3つのユニットが順に起動し、そろった後に前面の各項目を順に表示
#include <LovyanGFX.hpp>
#include <algorithm>
#include <string>
#include <vector>
#include "../model/state.h"
#include "base.h"
#include "unit.h"

namespace ui {
class FrontIntro {
  enum Unit { WIFI, CLOCK, EPG, UNITS };
  static constexpr uint32_t WIPE_MS = 700, WIPE_STEP_MS = 300;
  static constexpr uint32_t CLOSE_MS = 420, CLOSE_STEP_MS = 160;                  // ユニットが閉じる時間と、間隔
  static constexpr uint32_t CLOSED_MS = CLOSE_STEP_MS * (UNITS - 1) + CLOSE_MS;  // 全部閉じるまで
  int stage_ = -1;
  uint32_t start_ = 0;  // 終了の演出の開始時刻
  DotLog log_;
  std::vector<std::string> pending_;  // これからログに出す行
  bool connecting_ = false, revealing_ = false;

  // 左からp (0〜1) までを残し、続きを隠す処理
  static void wipe(LGFX_Sprite& g, const Rect& r, float p) {
    constexpr int EDGE_W = 2;
    if (p >= 1) return;
    const int x = r.x + (int)(r.w * std::max(p, 0.f));
    g.fillRect(x, r.y, r.x + r.w - x, r.h, BG);
    if (p > 0) g.fillRect(x, r.y, EDGE_W, r.h, ON);
  }

  // ユニット1つ。横画面は名前の下、縦画面は名前の右に状態
  void unit(LGFX_Sprite& g, const Rect& r, int index, uint32_t ms) const {
    static constexpr const char* NAMES[UNITS] = {"WI-FI", "CLOCK", "EPGSTATION"};
    constexpr int PAD_X = 8, NAME_Y = 5, STATUS_BOTTOM = 20, TAG_W = 14;
    BootItem item{NAMES[index], "STANDBY", BOOT_WAIT};
    if (index == stage_) { item.state = BOOT_RUN; item.result = "LINKING"; }
    if (index < stage_) { item.state = BOOT_OK; item.result = "ONLINE"; }
    if (tall(g)) { unitRow(g, r, item, ms); return; }
    const uint32_t text = unitBody(g, r, item.state, ms);
    dotText(g, item.name, r.x + PAD_X, r.y + NAME_Y, text);
    dotText(g, "0" + std::to_string(index + 1), r.x + r.w - TAG_W, r.y + NAME_Y, text);
    dotText(g, item.result, r.x + PAD_X, r.y + r.h - STATUS_BOTTOM, text, DOT_TALL);
  }

  // 英数字以外を置き換えた文字列。ドット文字にない文字の対策
  static std::string ascii(const std::string& text) {
    constexpr unsigned char FIRST = 0x20, LAST = 0x7E, TRAIL_MASK = 0xC0, TRAIL = 0x80;
    std::string out;
    for (unsigned char c : text) {
      if (c >= FIRST && c <= LAST) out += c;
      else if ((c & TRAIL_MASK) != TRAIL) out += '?';
    }
    return out;
  }

  // 段階が進んだときに追加するログ。すべて実際の値で、不明な項目は省略
  void report(int stage, const State& s, int64_t now) {
    const Link& link = s.link;
    const auto add = [this](const std::string& name, const std::string& value) {
      if (!value.empty()) pending_.push_back(name + ascii(value));
    };
    const auto count = [](size_t n, const char* unit) { return std::to_string(n) + unit; };
    if (stage == WIFI) {
      add("NET> SSID ", link.ssid);
      add("NET> ", "SEARCHING ACCESS POINT");
    } else if (stage == CLOCK) {
      add("NET> LINK UP CH", std::to_string(link.wifiChannel) + " " + std::to_string(s.rssi) + "DBM");
      add("NET> IP ", link.ip);
      add("NET> GATEWAY ", link.gateway);
    } else if (stage == EPG) {
      constexpr size_t BUFFER = 24;
      char clock[BUFFER] = "";
      const time_t seconds = (time_t)now;
      struct tm m;
      localtime_r(&seconds, &m);
      strftime(clock, sizeof clock, "%Y-%m-%d %H:%M:%S", &m);
      add("CLK> ", clock);
      add("CLK> SOURCE ", link.clockSource);
      add("EPG> HOST ", link.epgHost);
    } else {
      add("EPG> EPGSTATION ", link.epgVersion);
      add("EPG> ", count(link.channels, " CHANNELS"));
      add("EPG> ", count(s.reserves.size(), " RESERVES ") + count(s.recorded.size(), " RECORDED"));
      add("TVR> MIRAKURUN ", link.mirakurunVersion);
      if (!s.tuners.empty()) add("TVR> ", count(s.tuners.size(), " TUNERS"));
      if (!s.disks.empty()) add("DSK> ", count(s.disks.size(), " DISKS"));
      add("SYS> ", "ALL SYSTEMS ONLINE");
    }
  }

  // 待っている行を、一定の間隔で1行ずつログへ移動
  void feed(uint32_t ms) {
    constexpr uint32_t LINE_MS = 260;
    if (pending_.empty() || (!log_.lines.empty() && ms - log_.since < LINE_MS)) return;
    log_.lines.push_back(pending_.front());
    log_.since = ms;
    pending_.erase(pending_.begin());
  }

  static Rect unitRect(bool portrait, int i) {
    constexpr int WIDE_X = 8, WIDE_Y = 77, WIDE_W = 98, WIDE_H = 37, WIDE_PITCH = 103;
    constexpr int TALL_X = 10, TALL_Y = 157, TALL_W = 152, TALL_H = 25, TALL_PITCH = 27;
    if (portrait) return {TALL_X, TALL_Y + i * TALL_PITCH, TALL_W, TALL_H};
    return {WIDE_X + i * WIDE_PITCH, WIDE_Y, WIDE_W, WIDE_H};
  }
  static Rect logRect(bool portrait) {
    constexpr Rect WIDE = {8, 141, 304, 30}, TALL = {10, 276, 160, 40};
    if (portrait) return TALL;
    return WIDE;
  }

  // 接続中の表示の終了。ユニットは順番に閉じ、ログは古い行から消去
  void close(LGFX_Sprite& g, uint32_t ms, float passed) const {
    for (int i = 0; i < UNITS; ++i) {
      const Rect r = unitRect(tall(g), i);
      const float progress = (passed - i * CLOSE_STEP_MS) / CLOSE_MS;
      if (progress > 0) closeUnit(g, r, ON, progress); else unit(g, r, i, ms);
    }
    Rect area = logRect(tall(g));
    area.h *= std::max(1 - passed / CLOSED_MS, 0.f);
    dotLog(g, area, log_, ms);
  }

 public:
  bool active() const { return revealing_ || connecting_; }

  // 接続中の画面。段階は、済んだユニットの数
  void connect(LGFX_Sprite& g, const State& s, int64_t now, uint32_t ms) {
    const int stage = s.wifi + (s.wifi && s.timeReady) + s.epgOk;
    for (; stage_ < stage; report(stage_, s, now)) ++stage_;
    stage_ = stage;
    feed(ms);
    connecting_ = true;
    moving = true;
    for (int i = 0; i < UNITS; ++i) unit(g, unitRect(tall(g), i), i, ms);
    dotLog(g, logRect(tall(g)), log_, ms);
  }

  // 接続を終えた後の、ユニットの終了と各項目の順番の表示
  void reveal(LGFX_Sprite& g, uint32_t ms) {
    constexpr int ITEMS = 4;  // 番組名、残り時間、チューナー、空き容量
    constexpr Rect WIDE[ITEMS] = {{0, 76, 320, 40}, {224, 117, 96, 18}, {0, 141, 215, 21}, {216, 141, 104, 21}};
    constexpr Rect TALL[ITEMS] = {{0, 156, 172, 81}, {0, 254, 172, 19}, {0, 275, 172, 21}, {0, 297, 172, 19}};
    if (connecting_) {
      connecting_ = false;
      revealing_ = true;
      start_ = ms;
    }
    if (!revealing_) return;
    const float passed = ms - start_, opened = passed - CLOSED_MS;
    const Rect* items = WIDE;
    if (tall(g)) items = TALL;
    moving = true;
    for (int i = 0; i < ITEMS; ++i) wipe(g, items[i], (opened - i * WIPE_STEP_MS) / WIPE_MS);
    if (opened < 0) close(g, ms, passed);
    revealing_ = opened < (float)((ITEMS - 1) * WIPE_STEP_MS + WIPE_MS);
  }
};
inline FrontIntro frontIntro;
}  // namespace ui
