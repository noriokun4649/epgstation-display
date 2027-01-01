#pragma once
// 起動後の接続の段階表示。接続が速くても、各段階を最低STEP_MSの間表示
#include <Arduino.h>
#include "../model/state.h"

class Connecting {
  static constexpr uint32_t STEP_MS = 1300, COMPLETE_MS = 2600;  // COMPLETE_MSは、全ユニットの完了を見せる時間
  enum Step { WIFI, TIME, EPG, COMPLETE, DONE };
  int step_ = WIFI;
  uint32_t since_ = 0;
  bool wifi_ = false, epgOk_ = false, loaded_ = false, timeReady_ = false, timeKnown_ = false, started_ = false;

  bool finished(bool timeOk) const {
    if (step_ == WIFI) return wifi_;
    if (step_ == TIME) return timeOk || timeReady_;
    return loaded_;
  }

 public:
  // 通信タスクから受け取った直後の状態の記録
  void receive(const State& s) { wifi_ = s.wifi; epgOk_ = s.epgOk; loaded_ = s.loaded; timeReady_ = s.timeReady; }

  // 表示中の段階に合わせたsの書き換え。段階が進んだときだけtrue
  bool apply(State& s, bool timeOk, uint32_t ms) {
    if (step_ == DONE) return false;
    if (!started_) { started_ = true; since_ = ms; timeKnown_ = timeOk; }
    uint32_t stepMs = STEP_MS;
    if (step_ == COMPLETE) stepMs = COMPLETE_MS;
    const bool next = finished(timeOk) && ms - since_ >= stepMs;
    if (next) {
      ++step_;
      if (step_ == TIME && timeKnown_) ++step_;  // 再起動前の時刻が残っていれば省略
      since_ = ms;
    }
    s.wifi = step_ > WIFI && wifi_;
    s.timeReady = step_ > TIME;
    s.epgOk = step_ == COMPLETE || (step_ == DONE && epgOk_);
    s.loaded = step_ == DONE;
    return next;
  }
};
