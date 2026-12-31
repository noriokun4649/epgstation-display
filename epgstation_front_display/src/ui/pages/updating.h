#pragma once
// アップデート中の画面
#include <LovyanGFX.hpp>
#include <cmath>
#include <cstdint>
#include <string>
#include "../../font/font.h"
#include "../bar.h"
#include "../base.h"
#include "../digits.h"
#include "../front_layout.h"
#include "../seg14.h"
#include "../unit.h"
#include "boot.h"

namespace ui {
// アップデートの段階と表示の状態。UPDATE_PREPAREは、LAN内では認証、インターネット経由ではダウンロード
enum UpdateStage { UPDATE_PREPARE, UPDATE_WRITE, UPDATE_VERIFY, UPDATE_RESTART, UPDATE_STAGES };
struct UpdateState {
  std::string version;
  int stage = UPDATE_WRITE;
  bool online = false;              // インターネット経由かどうか
  float received = 0;               // ダウンロード済みの割合 (0〜1)
  float written = 0, verified = 0;  // 書き込みと照合済みの割合 (0〜1)
  float slide = 0;                  // バーが前面の位置から下へ移る割合 (0〜1)
};

// 書き込み先の地図。1マスが全体の一部分で、ダウンロード済みは暗い水色、書き込み済みは橙、照合済みは水色
struct UpdateLayout { Point label, version; lgfx::textdatum_t labelDatum, versionDatum; Point stage; int stageColumns, stagePitch, stageRowH; Point map; int columns, rows; };
inline void updateMap(LGFX_Sprite& g, const UpdateLayout& l, const UpdateState& u, uint32_t ms) {
  constexpr int PITCH = 10, CELL = 8;
  constexpr uint32_t BLINK_MS = 120;
  const int total = l.columns * l.rows, written = u.written * total, verified = u.verified * total, received = u.received * total;
  int head = written;  // 処理中のマス
  if (u.stage == UPDATE_PREPARE) head = received;
  for (int i = 0; i < total; ++i) {
    uint32_t color = colorIf(i < received, MID, OFF);
    if (i < written) color = AMBER;
    if (i == head && u.stage <= UPDATE_WRITE) color = colorIf(ms / BLINK_MS & 1, WHITE, AMBER);
    if (i < verified) color = ON;
    g.fillRect(l.map.x + i % l.columns * PITCH, l.map.y + i / l.columns * PITCH, CELL, CELL, color);
  }
}

// アップデート中の画面。起動画面と同じ骨組み
inline void updating(LGFX_Sprite& g, const UpdateState& u, uint32_t ms) {
  constexpr UpdateLayout WIDE = {.label = {16, 5}, .version = {304, 5}, .labelDatum = lgfx::top_left, .versionDatum = lgfx::top_right,
                                 .stage = {8, 80}, .stageColumns = 4, .stagePitch = 78, .stageRowH = 0,
                                 .map = {11, 104}, .columns = 30, .rows = 4};
  constexpr UpdateLayout TALL = {.label = {86, 10}, .version = {86, 30}, .labelDatum = lgfx::top_center, .versionDatum = lgfx::top_center,
                                 .stage = {10, 158}, .stageColumns = 2, .stagePitch = 78, .stageRowH = 20,
                                 .map = {12, 204}, .columns = 15, .rows = 7};
  const char* stageNames[UPDATE_STAGES] = {"AUTH", "WRITE", "VERIFY", "REBOOT"};
  if (u.online) stageNames[UPDATE_PREPARE] = "DOWNLOAD";
  constexpr const char* TITLES[UPDATE_STAGES] = {"LOAD", "WRITE", "CHECK", "BOOT"};
  constexpr int CELLS = 5, DIGIT_CELLS = 3, FULL = 100, UNIT_DX = 92, UNIT_DY = 20;
  const FrontLayout& front = frontLayout(tall(g));
  UpdateLayout l = WIDE;
  BootLayout boot = BOOT_WIDE;
  if (tall(g)) { l = TALL; boot = BOOT_TALL; }
  g.fillScreen(BG);
  g.setFont(&font16);
  const char* label = "OTA アップデート中";
  if (u.stage == UPDATE_RESTART) label = "再起動します";
  g.setTextDatum(l.labelDatum);
  g.setTextColor(AMBER);
  g.drawString(label, l.label.x, l.label.y);
  g.setTextDatum(l.versionDatum);
  g.setTextColor(MID);
  g.drawString(u.version.c_str(), l.version.x, l.version.y);
  seg14::text(g, front.channel.x, front.channel.y, SEG_W, SEG_H, front.channelPitch, TITLES[u.stage], CELLS, ON, OFF);

  const bool preparing = u.stage == UPDATE_PREPARE;
  float done = u.written;
  if (preparing) done = u.received;
  std::string percent = std::to_string((int)(done * FULL));
  percent.insert(0, DIGIT_CELLS - percent.size(), ' ');
  for (int i = 0; i < DIGIT_CELLS; ++i)  // 頻繁に変わるため、徐々に点灯する表示は対象外
    seg14::draw(g, front.clock.x + i * SEG_PITCH, front.clock.y, SEG_W, SEG_H, percent[i], AMBER, OFF);
  g.setFont(&font24);
  g.setTextDatum(lgfx::top_left);
  g.setTextColor(AMBER);
  g.drawString("%", front.clock.x + UNIT_DX, front.clock.y + UNIT_DY);
  g.setFont(&font16);

  const float rate = ease(u.slide);
  const auto between = [&](int a, int b) { return (int)std::lround(a + (b - a) * rate); };
  uint32_t color = colorIf(preparing, MID, AMBER);
  if (u.stage > UPDATE_WRITE) color = ON;
  bar(g, between(front.bar.x, boot.bar.x), between(front.bar.y, boot.bar.y), between(front.barW, boot.barW),
      FRONT_BAR_H, done, color, colorIf(u.online && !preparing, MID, OFF));  // 書き込みは、ダウンロード済みのバーに重ねて表示
  if (u.slide < 1) return;  // バーの移動後に残りを表示
  for (int i = 0; i < UPDATE_STAGES; ++i) {
    BootItem item{stageNames[i], "", BOOT_WAIT};
    if (i < u.stage) item.state = BOOT_OK;
    if (i == u.stage) item.state = BOOT_RUN;
    constexpr int GAP = 4, H = 18;
    unitRow(g, {l.stage.x + i % l.stageColumns * l.stagePitch, l.stage.y + i / l.stageColumns * l.stageRowH,
                l.stagePitch - GAP, H}, item, ms);
  }
  updateMap(g, l, u, ms);
}
}  // namespace ui
