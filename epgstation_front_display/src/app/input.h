#pragma once
// タッチとボタンの操作の読み取り
#include <Arduino.h>
#include "../device/board.h"
#include "../ui/ui.h"
#include "screen.h"

// 操作の種類。タッチとBOOTボタンのどちらからでも同じ動き
enum Action { NONE, TAP, HOLD, LEFT, RIGHT, UP, DOWN };

inline int tapX, tapY;  // 最後に触り始めた位置

// 画面の端から始めた上下スワイプの判定
inline bool fromEdge(Action a) {
  constexpr int TOP_PX = 30, BOTTOM_PX = 16;  // 下は一覧の行と重なるため狭め
  if (a == DOWN) return tapY < TOP_PX;
  return tapY >= lcd.height() - BOTTOM_PX;
}

inline bool dragging = false;  // 一覧を指で送っている間

inline int listRowH(const ui::View& view) { return ui::pageLayout(view.page, portrait()).rowH; }

// viewがあれば、一覧の上では指の動きに追従
inline Action readTouch(uint32_t ms, ui::View* view = nullptr, const State* s = nullptr) {
  constexpr int DRAG_PX = 12;
  constexpr int SWIPE_PX = 26, VERTICAL_PX = 60;  // 上下は誤操作を防ぐため長め
  constexpr uint32_t POLL_MS = 15, HOLD_MS = 700, RELEASE_MS = 40;
  static bool down = false, fired = false, moved = false;
  static int x0, y0, lastY;
  static uint32_t t0, lastSeen, lastPoll;
  if (ms - lastPoll < POLL_MS) return NONE;
  lastPoll = ms;
  int x, y;
  if (touch.read(x, y)) {
    if (!down) { down = true; fired = false; moved = false; t0 = ms; x0 = x; y0 = y; tapX = x; tapY = y;
      if (view && view->glide.active()) { view->glide = ui::Glide(); moved = true; }  // 滑っている一覧の停止のみ
    }
    lastSeen = ms;
    if (fired) return NONE;  // 1回触れるごとに操作は1つ
    if (dragging) {
      const int px = lastY - y;
      lastY = y;
      if (view) { view->glide.track(px, ms); view->drag(px, *s, listRowH(*view)); }
      return NONE;
    }
    const int dx = x - x0, dy = y - y0;
    if (view && abs(dy) >= DRAG_PX && abs(dy) > abs(dx)) {
      Action a = DOWN;
      int d = -1;
      if (dy < 0) { a = UP; d = 1; }
      if (!fromEdge(a) && view->canScroll(d, *s)) {
        dragging = moved = true;
        lastY = y;
        view->glide.grab(ms);
        return NONE;
      }
    }
    // 離すのを待たずに反応
    if (abs(dx) >= SWIPE_PX && abs(dx) >= abs(dy)) {
      fired = true;
      if (dx < 0) return LEFT;
      return RIGHT;
    }
    if (abs(dy) >= VERTICAL_PX) {
      fired = true;
      if (dy < 0) return UP;
      return DOWN;
    }
    if (abs(dy) >= SWIPE_PX) moved = true;  // 途中でやめた上下の動きは、タップにも長押しにも該当なし
    if (!moved && ms - t0 > HOLD_MS) { fired = true; return HOLD; }
    return NONE;
  }
  if (!down || ms - lastSeen < RELEASE_MS) return NONE;  // 一瞬の読み落としは無視
  down = false;
  if (dragging) {
    dragging = false;
    if (view) view->glide.last = ms;
  }
  if (fired || moved) return NONE;
  return TAP;
}

// BOOTボタンの操作 (短押し: 画面の移動 / 長押し: 明るさ)
struct ButtonPin {
  int pin;
  Action action;
  bool down = false, held = false;
  uint32_t t0 = 0;
  ButtonPin(int p, Action a) : pin(p), action(a) {}

  void begin() const { if (pin >= 0) pinMode(pin, INPUT_PULLUP); }
  bool pressed() const { return pin >= 0 && digitalRead(pin) == LOW; }
  Action read(uint32_t ms) {
    constexpr uint32_t HOLD_MS = 700, BOUNCE_MS = 30;
    const bool now = pressed();
    if (now && !down) { down = true; held = false; t0 = ms; }
    if (now && !held && ms - t0 > HOLD_MS) { held = true; return HOLD; }
    if (now || !down) return NONE;
    down = false;
    if (!held && ms - t0 > BOUNCE_MS) return action;
    return NONE;
  }
};
inline ButtonPin buttons[] = {{board::BUTTON, LEFT}, {board::BUTTON_NEXT, LEFT}, {board::BUTTON_BACK, RIGHT}};

inline Action readButton(uint32_t ms) {
  Action action = NONE;
  for (ButtonPin& b : buttons) {
    const Action a = b.read(ms);
    if (a != NONE) action = a;
  }
  return action;
}
