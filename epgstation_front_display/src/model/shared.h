#pragma once
// 通信と画面のタスクで共有する状態
#include <Arduino.h>
#include <atomic>
#include "settings.h"
#include "state.h"

inline Settings cfg;                // 起動時に読み込み (通信の項目の反映には再起動が必要)
inline State shared;               // 通信タスクが更新し、描画側がコピーして使う状態
inline TvState sharedTv;            // TVTestの状態。受け渡しはsharedと同じ方法
inline uint32_t tvVersion;
inline QueueHandle_t tvQueue;       // TVTestへの操作
inline std::atomic<bool> wantTv{false};     // TVTestの状態を表示中
inline uint32_t sharedVersion;      // sharedの更新回数
inline SemaphoreHandle_t lock_;
inline TaskHandle_t netHandle;
inline std::atomic<bool> updating{false};   // Wi-Fi経由の書き込み中
inline std::atomic<bool> wantOnAir{false};  // 放送中の一覧を表示中

inline bool timeOk() {
  constexpr time_t VALID_FROM = 1700000000;  // 時刻合わせ前との区別用
  return time(nullptr) > VALID_FROM;
}
