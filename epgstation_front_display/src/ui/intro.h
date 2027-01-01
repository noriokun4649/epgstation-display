#pragma once
// 起動後と切断後の接続の演出。3つのユニットが順に起動し、そろった後に前面の各項目を順に表示
#include <LovyanGFX.hpp>
#include <algorithm>
#include <string>
#include <vector>
#include "../model/state.h"
#include "base.h"
#include "unit.h"
#include "units.h"

namespace ui {
class FrontIntro {
 public:
  enum Unit { WIFI, CLOCK, EPG, UNITS };

 private:
  static constexpr uint32_t FAIL_MS = 20000;  // 段階が進まないときに、異常と判定するまでの時間
  static constexpr uint32_t WIPE_MS = 700, WIPE_STEP_MS = 300;
  int stage_ = -1;
  uint32_t start_ = 0;  // 終了の演出の開始時刻
  uint32_t since_ = 0;  // 今の段階の開始時刻
  uint32_t openedAt_ = 0;  // ユニットが開き始めた時刻
  DotLog log_;
  std::vector<std::string> pending_;  // これからログに出す行
  bool connecting_ = false, revealing_ = false;
  bool failed_ = false, clockFailed_ = false;

  // 左からp (0〜1) までを残し、続きを隠す処理
  static void wipe(LGFX_Sprite& g, const Rect& r, float p) {
    constexpr int EDGE_W = 2;
    if (p >= 1) return;
    const int x = r.x + (int)(r.w * std::max(p, 0.f));
    g.fillRect(x, r.y, r.x + r.w - x, r.h, BG);
    if (p > 0) g.fillRect(x, r.y, EDGE_W, r.h, ON);
  }

  // ユニットの状態。時刻は、合わないまま次の段階へ進むため別に判定
  BootItem itemOf(int index) const {
    static constexpr const char* NAMES[UNITS] = {"WI-FI", "CLOCK", "EPGSTATION"};
    if (index == CLOCK && index < stage_ && clockFailed_) return {NAMES[index], "NO SYNC", BOOT_ERROR};
    if (index < stage_) return {NAMES[index], "ONLINE", BOOT_OK};
    if (index > stage_) return {NAMES[index], "STANDBY", BOOT_WAIT};
    if (failed_) return {NAMES[index], "OFFLINE", BOOT_ERROR};
    return {NAMES[index], "LINKING", BOOT_RUN};
  }

  UnitItems items() const { return {{itemOf(WIFI), itemOf(CLOCK), itemOf(EPG)}}; }

  void add(const std::string& name, const std::string& value) {
    if (!value.empty()) pending_.push_back(name + dotAscii(value));
  }

  // 異常と判定したときに追加するログ。原因は実際の応答
  void reportFailure(const State& s) {
    constexpr int HTTP_OK = 200;
    if (stage_ == WIFI) {
      add("NET> ", "LINK FAILED");
      add("NET> ", s.link.wifiError);
    } else {
      std::string reason = "HTTP " + std::to_string(s.link.epgCode);
      if (s.link.epgCode <= 0) reason = "NO RESPONSE";
      if (s.link.epgCode == HTTP_OK) reason = "INVALID DATA";
      add("EPG> ", reason);
    }
    add("SYS> ", "SWIPE UP FOR SETTINGS");
  }

  // 段階が進んだときに追加するログ。すべて実際の値で、不明な項目は省略
  void report(int stage, const State& s, int64_t now) {
    const Link& link = s.link;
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
      if (clockFailed_) {
        add("CLK> ", "SYNC FAILED");
      } else {
        add("CLK> ", clock);
        add("CLK> SOURCE ", link.clockSource);
      }
      add("EPG> HOST ", link.epgHost);
    } else {
      add("EPG> EPGSTATION ", link.epgVersion);
      add("EPG> ", count(link.channels, " CHANNELS"));
      add("EPG> ", count(s.reserves.size(), " RESERVES ") + count(s.recorded.size(), " RECORDED"));
      add("TVR> MIRAKURUN ", link.mirakurunVersion);
      if (!s.tuners.empty()) add("TVR> ", count(s.tuners.size(), " TUNERS"));
      if (!s.disks.empty()) add("DSK> ", count(s.disks.size(), " DISKS"));
      if (clockFailed_) add("SYS> ", "ONLINE WITHOUT CLOCK"); else add("SYS> ", "ALL SYSTEMS ONLINE");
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

 public:
  // 段階は、済んだユニットの数
  static int stageOf(const State& s) { return s.wifi + (s.wifi && s.timeReady) + s.epgOk; }
  static bool linking(const State& s) { return !s.loaded || s.offline; }
  bool failed() const { return failed_; }
  // 異常の表示中は動きがないため、ログを出し終えた後は対象外
  bool active() const { return revealing_ || (connecting_ && !(failed_ && pending_.empty())); }

  // 接続の段階の更新
  void advance(const State& s, int64_t now, bool timeOk, uint32_t ms) {
    const int stage = stageOf(s);
    clockFailed_ = stage > CLOCK && !timeOk;
    if (!connecting_) openedAt_ = ms;
    if (!connecting_ || stage < stage_) {  // 起動後の最初の接続、または切断
      log_ = DotLog();
      pending_.clear();
      stage_ = stage - 1;
    }
    if (stage != stage_) {
      since_ = ms;
      failed_ = false;
    }
    for (; stage_ < stage; report(stage_, s, now)) ++stage_;
    if (!failed_ && stage_ < UNITS && ms - since_ > FAIL_MS) {
      failed_ = true;
      reportFailure(s);
    }
    feed(ms);
    connecting_ = true;
    revealing_ = false;
  }

  // 接続中の画面
  void connect(LGFX_Sprite& g, uint32_t ms) const {
    if (active()) moving = true;
    unitPanel(g, items(), log_, ms, ms - openedAt_);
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
    const float passed = ms - start_, opened = passed - UNITS_CLOSED_MS;
    const Rect* areas = WIDE;
    if (tall(g)) areas = TALL;
    moving = true;
    for (int i = 0; i < ITEMS; ++i) wipe(g, areas[i], (opened - i * WIPE_STEP_MS) / WIPE_MS);
    if (opened < 0) unitPanel(g, items(), log_, ms, UNITS_OPENED_MS, passed);
    revealing_ = opened < (float)((ITEMS - 1) * WIPE_STEP_MS + WIPE_MS);
  }
};
inline FrontIntro frontIntro;
}  // namespace ui
