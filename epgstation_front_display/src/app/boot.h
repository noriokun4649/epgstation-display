#pragma once
// 起動の演出と検査
#include <Arduino.h>
#include <WiFi.h>
#include <esp32-hal-bt.h>
#include <esp_flash.h>
#include <esp_heap_caps.h>
#include <functional>
#include "../device/board.h"
#include "../network/ota.h"
#include "../ui/ui.h"
#include "screen.h"

// PSRAMの一部に書いて読み戻す検査
inline bool testMemory() {
  constexpr size_t WORDS = 256 * 1024;
  constexpr uint32_t PATTERN = 0xA5A5A5A5;
  uint32_t* p = (uint32_t*)heap_caps_malloc(WORDS * sizeof(uint32_t), MALLOC_CAP_SPIRAM);
  if (!p) return false;
  bool ok = true;
  for (uint32_t mask : {PATTERN, ~PATTERN}) {
    for (size_t i = 0; i < WORDS; ++i) p[i] = i ^ mask;
    for (size_t i = 0; i < WORDS; ++i) ok &= p[i] == (i ^ mask);
  }
  heap_caps_free(p);
  return ok;
}

// 電池の電圧。充電回路の出力と区別できないため、USB給電中は電池なしでも電圧あり
inline ui::BootState checkBattery(std::string& r) {
  constexpr int SAMPLES = 16, DIVIDER = 3, EMPTY_MV = 1000, MV_PER_DIGIT = 100, DIGIT = 10;
  int total = 0;
  for (int i = 0; i < SAMPLES; ++i) total += analogReadMilliVolts(board::BATTERY);
  const int mv = total * DIVIDER / SAMPLES;
  if (mv < EMPTY_MV) { r = "NONE"; return ui::BOOT_NONE; }
  const int digits = (mv + MV_PER_DIGIT / 2) / MV_PER_DIGIT;
  r = std::to_string(digits / DIGIT) + "." + std::to_string(digits % DIGIT) + "V";
  return ui::BOOT_OK;
}

// Bluetoothの起動と停止の確認。使用しないため、確認後にメモリを解放
extern "C" bool bleInUse(void) { return true; }  // コアによる起動前のメモリ解放の防止
inline bool testBluetooth() {
  const bool ok = btStart() && btStop();
  btMemRelease(BT_MODE_BTDM);
  return ok;
}

inline bool testWifi() {
  WiFi.persistent(false);
  return WiFi.mode(WIFI_STA);
}

// 起動時の検査。戻り値は状態、rは画面に出す結果
struct Check { const char* name; std::function<ui::BootState(std::string&)> run; };

inline ui::BootState passed(bool ok, std::string& r, const std::string& text) {
  r = text;
  if (ok) return ui::BOOT_OK;
  r = "NG";
  return ui::BOOT_ERROR;
}

inline std::vector<Check> bootChecks() {
  constexpr int MIN_TEMP = -20, MAX_TEMP = 100;
  constexpr uint32_t MEGA = 1024 * 1024;
  std::vector<Check> checks = {
    {"CONFIG", [](std::string& r) { return passed(cfg.ready(), r, "OK"); }},
    {"MEMORY", [](std::string& r) { return passed(testMemory(), r, std::to_string(ESP.getPsramSize() / MEGA) + "MB"); }},
    {"FLASH", [](std::string& r) {
      uint32_t actual = 0, expected = 0;  // 部品から読んだ容量と、書き込み時の設定
      const bool ok = esp_flash_get_physical_size(nullptr, &actual) == ESP_OK &&
                      esp_flash_get_size(nullptr, &expected) == ESP_OK && actual >= expected;
      return passed(ok, r, std::to_string(actual / MEGA) + "MB");
    }}};
  if (board::SD_CLK >= 0) checks.push_back({"SD", [](std::string& r) {
    uint64_t bytes = 0;
    const esp_err_t error = board::findCard(bytes);
    if (error == ESP_ERR_TIMEOUT) { r = "NONE"; return ui::BOOT_NONE; }
    return passed(error == ESP_OK, r, ui::cardSize(bytes));
  }});
  if (board::BATTERY >= 0) checks.push_back({"BATTERY", checkBattery});  // Wi-Fiの開始後は測定不可
  checks.push_back({"TEMP", [](std::string& r) {
    const int t = (int)temperatureRead();
    return passed(t > MIN_TEMP && t < MAX_TEMP, r, std::to_string(t) + "C");
  }});
  checks.push_back({"TOUCH", [](std::string& r) { return passed(touch.begin(), r, "OK"); }});
  checks.push_back({"BT", [](std::string& r) { return passed(testBluetooth(), r, "OK"); }});
  checks.push_back({"WI-FI", [](std::string& r) { return passed(testWifi(), r, "OK"); }});
  return checks;
}

// 別のコアでの検査。終わるまでdrawを繰り返し、画面の動きを継続
inline ui::BootState runCheck(const Check& check, std::string& result, const std::function<void()>& draw) {
  constexpr int STACK_BYTES = 8192;
  struct Job { const Check& check; std::string result; ui::BootState state; TaskHandle_t waiter; };
  Job job{check, "", ui::BOOT_ERROR, xTaskGetCurrentTaskHandle()};
  const auto body = [](void* arg) {
    Job& j = *(Job*)arg;
    j.state = j.check.run(j.result);
    xTaskNotifyGive(j.waiter);
    vTaskDelete(nullptr);
  };
  if (xTaskCreatePinnedToCore(body, "check", STACK_BYTES, &job, 1, nullptr, 0) == pdPASS) {
    while (!ulTaskNotifyTake(pdTRUE, 0)) draw();
  } else {
    job.state = check.run(job.result);
  }
  result = job.result;
  return job.state;
}

// 点灯試験。バックライトも徐々に点灯
inline void wakeDisplay() {
  constexpr uint32_t LAMP_MS = 900, WAKE_MS = 300;
  animate(LAMP_MS, [&](float p) {
    ui::lampTest(canvas, p);
    lcd.setBrightness(cfg.brightness * std::min(p * LAMP_MS / WAKE_MS, 1.f));
  });
  lcd.setBrightness(cfg.brightness);
}

// 起動の演出と検査。表示するのは実際の検査結果のみ
inline void bootSequence() {
  constexpr uint32_t HELLO_MS = 150, MOVE_MS = 300, TURN_MS = 550;
  constexpr uint32_t RUN_MS = 320, ERROR_MS = 900, WAIT_MS = 300, SLIDE_MS = 450;
  constexpr size_t CELLS = 5;
  show("HELLO", HELLO_MS);
  animate(MOVE_MS, [](float p) { canvas.fillScreen(ui::BG); ui::bootTitle(canvas, "HELLO", p); });

  const std::string version = ota::versionLabel();
  const std::vector<Check> checks = bootChecks();
  std::vector<ui::BootItem> items;
  for (const Check& c : checks) items.push_back({c.name, ""});
  std::string title = "HELLO";
  ui::DotLog log;
  const auto print = [&log](const std::string& line) {
    log.lines.push_back(line);
    log.since = millis();
  };
  constexpr uint32_t KILO = 1024;
  print("SYS> CPU " + std::to_string(getCpuFrequencyMhz()) + "MHZ");
  print("SYS> HEAP " + std::to_string(ESP.getFreeHeap() / KILO) + "KB FREE");
  const auto draw = [&](float done, float closing = 0, float slide = 0) {
    const uint32_t now = millis();
    seg14::glow.begin(now);
    ui::boot(canvas, version, items, log, done / items.size(), title, now, closing, slide);
  };
  // 見出しの1文字ずつの入れ替え。隠れている項目も順に表示
  const auto turn = [&](const std::string& next, float done) {
    const std::string from = title;
    animate(TURN_MS, [&](float p) {
      const size_t count = std::min((size_t)(p * CELLS) + 1, CELLS);
      title = next.substr(0, count) + from.substr(count);
      for (size_t i = 0; i < items.size() * count / CELLS; ++i)
        if (items[i].state == ui::BOOT_HIDDEN) items[i].state = ui::BOOT_WAIT;
      draw(done);
    });
    title = next;
  };
  seg14::glow.instant = true;  // 移動してきた文字を点灯したまま引き継ぎ
  draw(0);
  seg14::glow.instant = false;
  turn("CHECK", 0);

  bool failed = false;
  for (size_t i = 0; i < checks.size(); ++i) {
    ui::BootItem& item = items[i];
    item.state = ui::BOOT_RUN;
    const uint32_t start = millis();
    std::string result;
    const ui::BootState state = runCheck(checks[i], result, [&] { draw(i); canvas.pushSprite(0, 0); });
    const std::string line = item.name + " " + result + " " + std::to_string(millis() - start) + "MS";
    Serial.printf("[boot] %s\n", line.c_str());
    print("CHK> " + line);
    animate(RUN_MS, [&](float p) { draw(i + p); });  // 一瞬で終わる検査も見える長さ
    item.state = state;
    item.result = result;
    if (state == ui::BOOT_OK) item.result = "OK";  // 測定値はログに表示
    if (state != ui::BOOT_ERROR) continue;
    if (!failed) turn("ERROR", i + 1);
    failed = true;
    animate(ERROR_MS, [&](float) { draw(i + 1); });
  }
  if (failed) print("SYS> SELF TEST FAILED"); else print("SYS> SELF TEST PASSED");
  if (!failed) turn("WAIT ", items.size());  // 前面の接続待ちと同じ表示
  animate(WAIT_MS, [&](float) { draw(items.size()); });
  const uint32_t closedMs = ui::bootClosedMs(items.size());
  animate(closedMs, [&](float p) { draw(items.size(), p * closedMs); });
  // 前面のバーの位置への移動。接続の進み具合の0に合わせて消灯
  animate(SLIDE_MS, [&](float p) { draw((1 - p) * items.size(), closedMs, p); });
}
