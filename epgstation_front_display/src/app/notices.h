#pragma once
// 画面に出すお知らせの受付
#include <Arduino.h>
#include "../model/shared.h"
#include "../service/notice.h"

inline Notifier notifier;

// 設定でオフのときは表示なし
inline void notify(const std::string& title, const std::string& body) {
  if (!cfg.notice) return;
  Notice n{title, body};
  if (timeOk()) n.at = time(nullptr);
  notifier.add(n);
}
