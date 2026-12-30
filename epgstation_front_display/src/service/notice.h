#pragma once
// 状態の変化から作成するお知らせ (描画には依存なし)
#include <algorithm>
#include <deque>
#include <string>
#include <vector>
#include "../model/state.h"

struct Notice { std::string title, body; bool alert = false; int64_t at = 0; bool keep = false; };  // keep = 長めに表示

class Notifier {
  static constexpr uint32_t SHOW_MS = 6000, ALERT_MS = 20000;
  static constexpr int64_t SOON_SEC = 300;
  static constexpr int64_t START_GRACE_SEC = 90;   // 開始の遅れとみなす時間
  static constexpr int64_t START_GAP_SEC = 180;    // 予約と録画の開始時刻の差の許容範囲
  static constexpr int64_t EARLY_END_SEC = 120;    // 途中終了とみなす残り時間
  static constexpr size_t MAX_QUEUE = 6, MAX_HISTORY = 12, MAX_WAITING = 12;

  std::deque<Notice> queue_;
  std::vector<Program> recs_;       // 前回の録画中番組
  std::vector<Program> soon_;       // 開始が近い予約。録画が始まるまで監視
  std::vector<int64_t> finished_;   // ドロップ数の確認を待つ録画ID
  std::deque<Notice> history_;      // 新しい順
  int64_t now_ = 0;
  int conflicts_ = 0;
  bool diskLow_ = false, ready_ = false, showing_ = false;
  uint32_t shownAt_ = 0;

  static bool has(const std::vector<Program>& list, int64_t id) {
    return std::any_of(list.begin(), list.end(), [id](const Program& p) { return p.id == id; });
  }
  void push(const std::string& title, const std::string& body, bool alert) {
    const Notice n{title, body, alert, now_};
    if (queue_.size() < MAX_QUEUE) queue_.push_back(n);
    history_.push_front(n);
    if (history_.size() > MAX_HISTORY) history_.pop_back();
  }

  void checkSoon(const State& s, int64_t now) {
    for (const Program& p : s.reserves) {
      const int64_t left = p.start - now;
      if (left <= 0 || left > SOON_SEC || has(soon_, p.id)) continue;
      soon_.push_back(p);
      push("まもなく録画", p.name, false);
    }
    for (size_t i = 0; i < soon_.size();) {
      const Program& p = soon_[i];
      bool done = false;
      if (now < p.start) {
        done = !has(s.reserves, p.id);  // 開始前に消えた予約は、取り消しか時刻の変更
      } else if (std::any_of(s.recs.begin(), s.recs.end(), [&p](const Program& r) {
        return r.channelId == p.channelId && r.start >= p.start - START_GAP_SEC;  // 同じ局の前の番組は除外
      })) {
        done = true;
      } else if (now > p.start + START_GRACE_SEC) {
        push("録画が始まっていません", p.name, true);
        done = true;
      }
      if (done) soon_.erase(soon_.begin() + i); else ++i;
    }
  }

  void checkFinished(const State& s, bool timeOk) {
    for (const Program& p : recs_) {
      if (has(s.recs, p.id)) continue;
      if (timeOk && now_ < p.end - EARLY_END_SEC) push("録画が途中で終わりました", p.name, true);
      else push("録画完了", p.name, false);
      finished_.push_back(p.id);
      if (finished_.size() > MAX_WAITING) finished_.erase(finished_.begin());
    }
    for (const Recorded& r : s.recorded) {
      const auto it = std::find(finished_.begin(), finished_.end(), r.program.id);
      if (it == finished_.end() || r.drops < 0) continue;
      if (r.drops > 0) push("録画にドロップ " + std::to_string(r.drops) + "件", r.program.name, true);
      finished_.erase(it);
    }
  }

 public:
  // アップデートの結果。同じ内容の繰り返しは1件に集約
  void add(const Notice& n) {
    const auto same = [&n](const Notice& o) { return o.title == n.title && o.body == n.body; };
    if (queue_.empty() || !same(queue_.back())) {
      if (queue_.size() < MAX_QUEUE) queue_.push_back(n);
    } else if (queue_.size() == 1) {
      showing_ = false;  // 表示時間の数え直し
    }
    if (!history_.empty() && same(history_.front())) history_.pop_front();
    history_.push_front(n);
    if (history_.size() > MAX_HISTORY) history_.pop_back();
  }

  void update(const State& s, int64_t now, bool timeOk) {
    if (!s.epgOk || !s.loaded) return;  // 接続エラーによる変化は対象外
    const bool low = diskLow(s);
    now_ = 0;
    if (timeOk) now_ = now;
    if (ready_) {
      for (const Program& p : s.recs) if (!has(recs_, p.id)) push("録画開始", p.name, false);
      checkFinished(s, timeOk);
      if (s.conflicts > conflicts_) push("予約が競合しています", std::to_string(s.conflicts) + "件", true);
      if (low && !diskLow_) push("空き容量が少なくなっています", "", true);
    }
    recs_ = s.recs;
    conflicts_ = s.conflicts;
    diskLow_ = low;
    ready_ = true;
    if (timeOk) checkSoon(s, now);
  }

  // 表示中のお知らせ。なければnullptr
  const Notice* current(uint32_t ms) {
    uint32_t limit = SHOW_MS;
    if (!queue_.empty() && (queue_.front().alert || queue_.front().keep)) limit = ALERT_MS;
    if (showing_ && ms - shownAt_ >= limit) { queue_.pop_front(); showing_ = false; }
    if (queue_.empty()) return nullptr;
    if (!showing_) { showing_ = true; shownAt_ = ms; }
    return &queue_.front();
  }
  const std::deque<Notice>& history() const { return history_; }
  void dismiss() {
    if (!queue_.empty()) queue_.pop_front();
    showing_ = false;
  }
};
