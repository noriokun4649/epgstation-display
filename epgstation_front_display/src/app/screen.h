#pragma once
// 液晶への表示、明るさ、描画の速さ
#include <Arduino.h>
#include <driver/gpio.h>
#include <functional>
#include <vector>
#include "../device/board.h"
#include "../model/shared.h"
#include "../model/stamp.h"
#include "../ui/ui.h"

inline LGFX lcd;
inline LGFX_Sprite canvas(&lcd);
inline Touch touch;

inline bool portrait() { return lcd.height() > lcd.width(); }

// 起動直後のバックライト消灯。setup()より前に実行
__attribute__((constructor)) static void darkBacklight() {
  const gpio_num_t pin = (gpio_num_t)board::LCD_BL;
  gpio_set_level(pin, 0);
  gpio_set_direction(pin, GPIO_MODE_OUTPUT);
}

// 発熱を抑えるため、動きや操作のない間は低速
inline void setFast(bool fast) {
  constexpr uint32_t FAST_MHZ = 240, SLOW_MHZ = 80;  // Wi-Fiに必要な最低が80MHz
  uint32_t mhz = SLOW_MHZ;
  if (fast) mhz = FAST_MHZ;
  if (getCpuFrequencyMhz() != mhz) setCpuFrequencyMhz(mhz);
}

// 1行分の画素の照合値 (FNV-1aを32ビット単位で計算)
inline uint32_t rowHash(const uint32_t* data, size_t words) {
  constexpr uint32_t BASIS = 2166136261u, PRIME = 16777619u;
  uint32_t hash = BASIS;
  for (size_t i = 0; i < words; ++i) hash = (hash ^ data[i]) * PRIME;
  return hash;
}

// 液晶への転送。前回から変わった行だけを送り、一定の間隔で全体を更新
inline std::vector<uint32_t> shownRows;  // 液晶に出ている行の照合値。空なら全体を転送
inline void present() {
  constexpr uint32_t REFRESH_MS = 10000;
  constexpr int NO_ROW = -1;
  static uint32_t refreshedAt = 0;
  const uint32_t now = millis();
  const int height = canvas.height();
  const size_t words = canvas.bufferLength() / sizeof(uint32_t) / height;
  const uint32_t* row = (const uint32_t*)canvas.getBuffer();
  const bool all = shownRows.empty() || now - refreshedAt > REFRESH_MS;
  if (all) { shownRows.resize(height); refreshedAt = now; }
  int from = NO_ROW;  // 送る範囲の最初の行
  const auto send = [&](int end) {
    if (from == NO_ROW) return;
    lcd.setClipRect(0, from, canvas.width(), end - from);
    canvas.pushSprite(0, 0);
    from = NO_ROW;
  };
  lcd.startWrite();
  for (int y = 0; y < height; ++y, row += words) {
    const uint32_t hash = rowHash(row, words);
    if (!all && hash == shownRows[y]) { send(y); continue; }
    shownRows[y] = hash;
    if (from == NO_ROW) from = y;
  }
  send(height);
  lcd.clearClipRect();
  lcd.endWrite();
}

// 1文字ずつ点灯し、全部点いてからmsの間表示
inline void show(const char* msg, uint32_t ms) {
  constexpr uint32_t DELAY_MS = 250, STEP_MS = 130;
  setFast(true);
  seg14::Glow& glow = seg14::glow;
  const uint32_t delayMs = glow.delayMs, stepMs = glow.stepMs;
  glow.delayMs = DELAY_MS;
  glow.stepMs = STEP_MS;
  glow.restart();
  const uint32_t start = millis();
  uint32_t settledAt = 0;
  while (!settledAt || millis() - settledAt < ms) {
    const uint32_t now = millis();
    glow.begin(now);
    ui::message(canvas, msg);
    present();
    if (!settledAt && glow.settled()) settledAt = stamp(now);
  }
  glow.delayMs = delayMs;
  glow.stepMs = stepMs;
}

// 画面の向きの反映。縦横で大きさが変わるため描画バッファも再作成
inline bool applyRotation() {
  touch.rot = cfg.rot;
  lcd.setRotation(cfg.rot);
  canvas.deleteSprite();
  shownRows.clear();
  return canvas.createSprite(lcd.width(), lcd.height()) != nullptr;
}

// 一定時間の描画の繰り返し。drawの引数は進み具合 (0〜1)
inline void animate(uint32_t ms, const std::function<void(float)>& draw) {
  const uint32_t start = millis();
  for (uint32_t t = 0; t < ms; t = millis() - start) {
    draw((float)t / ms);
    present();
  }
}

// 明るさを1段上げる処理 (最大の次は最小の段)
constexpr int LIGHT_STEPS[] = {40, 100, 180, 255};
inline void raiseBrightness() {
  int next = LIGHT_STEPS[0];
  for (int v : LIGHT_STEPS) if (v > cfg.brightness) { next = v; break; }
  cfg.brightness = next;
}

// 明るさの反映。夜間は、操作してしばらくの間だけ通常の明るさ
// 戻り値は消灯中かどうか
inline bool updateBrightness(bool off, uint32_t idleMs, bool force, bool qr) {
  constexpr uint32_t NIGHT_WAKE_MS = 30000;
  constexpr int DARK_DIVISOR = 8;
  static int last = -1;
  bool dark = false;
  if (timeOk() && idleMs > NIGHT_WAKE_MS) {
    const time_t now = time(nullptr);
    struct tm m;
    localtime_r(&now, &m);
    const bool night = cfg.inNight(m.tm_hour);
    dark = night;
    off |= night && cfg.nightOff;
  }
  int value = cfg.brightness;
  if (dark) value = cfg.brightness / DARK_DIVISOR + 1;
  constexpr int QR_BRIGHTNESS = 40;  // カメラでの白飛びを防ぐ明るさ
  if (qr) value = std::min(value, QR_BRIGHTNESS);
  if (off) value = 0;
  if (force || value != last) lcd.setBrightness(value);
  last = value;
  return off;
}

// 描き直しが必要か。流れる文字は一定の間隔、止まっている画面は秒の変わり目と、変化や操作のあったときだけ
inline bool needsDraw(uint32_t ms, bool changed) {
  constexpr uint32_t MOVING_MS = 44, STILL_MS = 250;  // 44ms = 横スクロールの2px分
  static uint32_t drawnAt = 0;
  static time_t second = 0;
  const time_t now = time(nullptr);
  uint32_t interval = STILL_MS;
  if (ui::moving) interval = MOVING_MS;
  if (!changed && now == second && ms - drawnAt < interval) return false;
  drawnAt = ms;
  second = now;
  return true;
}
