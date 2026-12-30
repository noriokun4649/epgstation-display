#pragma once
// microSDの抜き差しの監視。検出用のピンがないため、一定の間隔でカードの応答を確認
#include <Arduino.h>
#include <atomic>
#include "../device/board.h"
#include "../model/shared.h"
#include "../ui/ui.h"
#include "notices.h"

inline std::atomic<int> cardState{CARD_UNKNOWN};
inline std::atomic<uint64_t> cardBytes{0};

inline void cardTask(void*) {
  constexpr uint32_t POLL_MS = 2000;
  constexpr int REMOVED_COUNT = 2;  // 一時的な応答の失敗と区別するための回数
  int missed = 0;
  for (;; vTaskDelay(pdMS_TO_TICKS(POLL_MS))) {
    if (updating) continue;
    uint64_t bytes = 0;
    const esp_err_t error = board::findCard(bytes);
    if (error == ESP_OK) {
      missed = 0;
      cardBytes = bytes;
      cardState = CARD_READY;
    } else if (error == ESP_ERR_TIMEOUT && ++missed >= REMOVED_COUNT) {
      cardState = CARD_NONE;
    }
  }
}

inline void startCardWatch() {
  constexpr int STACK_BYTES = 6144;
  if (board::SD_CLK < 0) return;
  xTaskCreatePinnedToCore(cardTask, "card", STACK_BYTES, nullptr, 1, nullptr, 0);
}

// 状態が変わったときのお知らせ。起動後の最初の結果は対象外
inline void checkCard() {
  static int last = CARD_UNKNOWN;
  const int now = cardState;
  if (now == last) return;
  if (last != CARD_UNKNOWN) {
    if (now == CARD_READY) notify("SDカードが挿入されました", ui::cardSize(cardBytes));
    else notify("SDカードが取り外されました", "");
  }
  last = now;
}
