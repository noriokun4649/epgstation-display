#pragma once
// 再起動の演出。設定の保存と、設定モードの出入りで共通
#include <Arduino.h>
#include <WiFi.h>
#include <functional>
#include <string>
#include <vector>
#include "../network/ota.h"
#include "../network/portal.h"
#include "../ui/ui.h"
#include "screen.h"

// 復帰しない待機
[[noreturn]] inline void halt() {
  constexpr uint32_t WAIT_MS = 1000;
  while (true) delay(WAIT_MS);
}

// titleFromは、今出ている見出し。前面と同じ位置へ移してから、1文字ずつ入れ替え
// firstは最初のユニットの名前と、済んだ後の状態。pollは通信を切るまでの間に繰り返す処理
[[noreturn]] inline void restartWith(const ui::TitleStart& titleFrom, const std::string& title, const ui::BootItem& first,
                                     const std::vector<std::string>& lines, const std::function<void()>& poll) {
  constexpr uint32_t FIRST_MS = 1800, STEP_MS = 700, LINE_MS = 260, MOVE_MS = 300, TURN_MS = 550;  // FIRST_MSは、ブラウザが応答を受け取る時間を含む長さ
  setFast(true);
  updating = true;  // ほかの通信の停止
  ota::confirm();   // 操作できているので、今の版を確定
  lcd.setBrightness(cfg.brightness);
  if (!titleFrom.text.empty()) animate(MOVE_MS, [&](float p) {
    canvas.fillScreen(ui::BG);
    ui::moveTitle(canvas, ui::titleCells(titleFrom.text).c_str(), titleFrom.place, ui::headline(portrait()), p);
    poll();
  });
  ui::RestartState s;
  s.items = {{{first.name, "WRITING", ui::BOOT_RUN}, {"LINK", "ONLINE", ui::BOOT_WAIT}, {"SYSTEM", "STANDBY", ui::BOOT_WAIT}}};
  const auto print = [&s](const std::string& line) {
    s.log.lines.push_back(ui::dotAscii(line));
    s.log.since = millis();
  };
  const uint32_t start = millis();
  std::string oldTitle = titleFrom.text, newTitle = title;
  uint32_t turnedAt = start;
  const auto draw = [&] {
    const uint32_t now = millis();
    s.opening = now - start;
    s.title = ui::turnedTitle(oldTitle, newTitle, (float)(now - turnedAt) / TURN_MS);
    seg14::glow.begin(now);
    ui::restarting(canvas, s, now);
  };
  const auto step = [&](int index, uint32_t ms, const std::function<void()>& work) {
    animate(ms, [&](float p) {
      s.progress = (index + p) / ui::UNIT_COUNT;
      work();
      draw();
    });
  };
  const auto finish = [&s](int index, const std::string& result) {
    s.items[index].state = ui::BOOT_OK;
    s.items[index].result = result;
  };

  seg14::glow.instant = true;  // 移動してきた文字を点灯したまま引き継ぎ
  seg14::glow.begin(start);
  s.title = ui::titleCells(titleFrom.text);
  ui::restarting(canvas, s, start);
  seg14::glow.instant = false;

  size_t printed = 0;
  step(0, FIRST_MS, [&] {
    if (printed < lines.size() && (!printed || millis() - s.log.since > LINE_MS)) print(lines[printed++]);
    poll();
  });
  finish(0, first.result);

  s.items[1] = {"LINK", "CLOSING", ui::BOOT_RUN};
  WiFi.softAPdisconnect();
  WiFi.disconnect();
  print("NET> LINK CLOSED");
  step(1, STEP_MS, [] {});
  finish(1, "CLOSED");

  oldTitle = newTitle;
  newTitle = "BOOT";
  turnedAt = millis();
  s.items[2] = {"SYSTEM", "REBOOT", ui::BOOT_RUN};
  print("SYS> REBOOT");
  step(2, STEP_MS, [] {});
  finish(2, "REBOOT");

  // ユニットを閉じ、残った文字とバーは消灯
  animate(ui::UNITS_CLOSED_MS, [&](float p) {
    s.closing = p * ui::UNITS_CLOSED_MS;
    s.progress = 1 - p;
    draw();
    lcd.setBrightness(cfg.brightness * (1 - ui::ease(p)));
  });
  lcd.setBrightness(0);
  ESP.restart();
  halt();
}

// 保存した内容をすべて消去した後の再起動。次の起動は設定モード
[[noreturn]] inline void restartErased() {
  restartWith({}, "RESET", {"CONFIG", "ERASED"}, {"CFG> ALL SETTINGS ERASED", "SYS> NEXT MODE SETUP"}, [] {});
}

// 設定を保存した後の再起動。表示するのは、保存先から読み直した値
[[noreturn]] inline void restartSaved(const ui::TitleStart& titleFrom, const std::function<void()>& poll) {
  const Settings saved = store::load();
  const auto host = [](const std::string& url) { return url.substr(url.find_last_of('/') + 1); };
  std::vector<std::string> lines = {"CFG> SSID " + saved.ssid, "CFG> EPG " + host(saved.epg)};
  if (!saved.mirakurun.empty()) lines.push_back("CFG> TVR " + host(saved.mirakurun));
  std::string address = saved.ip;
  if (saved.dhcp) address = "DHCP";
  lines.push_back("CFG> IP " + address);
  restartWith(titleFrom, "SAVE", {"CONFIG", "SAVED"}, lines, poll);
}
