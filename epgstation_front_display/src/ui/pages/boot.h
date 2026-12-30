#pragma once
// 起動画面
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "../bar.h"
#include "../base.h"
#include "../digits.h"
#include "../front_layout.h"
#include "../seg14.h"
#include "../unit.h"

namespace ui {
// 起動画面の配置。見出しは前面の局番号と同じ位置
struct BootLayout { Point version; Rect log; int x, y, w, h, rowH, columns, columnPitch; Point bar; int barW; };
constexpr BootLayout BOOT_WIDE = {
  .version = {16, 5}, .log = {166, 6, 150, 70},
  .x = 8, .y = 82, .w = 98, .h = 19, .rowH = 21, .columns = 3, .columnPitch = 103, .bar = {8, 151}, .barW = 304};
constexpr BootLayout BOOT_TALL = {
  .version = {86, 26}, .log = {10, 301, 160, 18},
  .x = 10, .y = 103, .w = 152, .h = 18, .rowH = 20, .columns = 1, .columnPitch = 0, .bar = {10, 287}, .barW = 152};

// 全セグメントの点灯試験。光が左から右へ通過 (progress: 0〜1)
inline void lampTest(LGFX_Sprite& g, float progress) {
  constexpr int CELLS = 5;
  constexpr float SPREAD = 1.8f;  // 光の幅 (文字数)
  const BigText c = bigText(g);
  const float center = progress * (CELLS - 1 + SPREAD * 2) - SPREAD;
  const int left = (g.width() - c.width(CELLS)) / 2, top = (g.height() - c.h) / 2;
  g.fillScreen(BG);
  for (int i = 0; i < CELLS; ++i) {
    const float level = std::max(0.f, 1 - std::fabs(center - i) / SPREAD);
    seg14::draw(g, left + i * c.pitch, top, c.w, c.h, seg14::ALL, seg14::mix(OFF, ON, level), OFF);
  }
}

// 中央の大きな文字から、起動画面の見出しへの移動 (progress: 0〜1)
inline void bootTitle(LGFX_Sprite& g, const char* s, float progress) {
  const BigText from = bigText(g);
  const FrontLayout& l = frontLayout(tall(g));
  const float rate = ease(progress);
  const auto between = [&](float a, float b) { return a + (b - a) * rate; };
  const int n = strlen(s);
  const float x = between((g.width() - from.width(n)) / 2, l.channel.x), y = between((g.height() - from.h) / 2, l.channel.y);
  for (int i = 0; i < n; ++i)
    seg14::draw(g, x + i * between(from.pitch, l.channelPitch), y, between(from.w, SEG_W), between(from.h, SEG_H), s[i], ON, OFF);
}


// 検査の項目を順番に閉じる時間 (ms)
constexpr uint32_t BOOT_CLOSE_MS = 340, BOOT_CLOSE_STEP_MS = 75;
inline uint32_t bootClosedMs(size_t items) { return BOOT_CLOSE_STEP_MS * (items - 1) + BOOT_CLOSE_MS; }

// 起動時の検査の一覧と進み具合 (0〜1)。closingは項目を閉じ始めてからの時間 (ms)、slideはバーが前面の位置へ移る割合
inline void boot(LGFX_Sprite& g, const std::string& version, const std::vector<BootItem>& items, const DotLog& log,
                 float progress, const std::string& title, uint32_t ms, float closing = 0, float slide = 0) {
  constexpr int TITLE_CELLS = 5;
  const FrontLayout& front = frontLayout(tall(g));
  BootLayout l = BOOT_WIDE;
  if (tall(g)) l = BOOT_TALL;
  const bool failed = std::any_of(items.begin(), items.end(), [](const BootItem& i) { return i.state == BOOT_ERROR; });
  const uint32_t color = colorIf(failed, RED, ON);
  const float rate = ease(slide);
  const auto between = [&](int a, int b) { return (int)std::lround(a + (b - a) * rate); };
  const int barY = between(l.bar.y, front.bar.y);
  g.fillScreen(BG);
  seg14::text(g, front.channel.x, front.channel.y, SEG_W, SEG_H, front.channelPitch, title.c_str(), TITLE_CELLS, color, OFF);
  int versionX = l.version.x;
  if (tall(g)) versionX -= DOT_W * (int)version.size() / 2;
  dotText(g, version, versionX, l.version.y, MID, DOT_TALL);
  Rect area = l.log;
  area.h *= std::max(1 - closing / bootClosedMs(items.size()), 0.f);  // 項目と一緒に、古い行から消去
  dotLog(g, area, log, ms);
  const int rows = (items.size() + l.columns - 1) / l.columns;
  for (int i = 0; i < (int)items.size(); ++i) {
    const Rect r = {l.x + i / rows * l.columnPitch, l.y + i % rows * l.rowH, l.w, l.h};
    const float progress = (closing - i * BOOT_CLOSE_STEP_MS) / BOOT_CLOSE_MS;
    if (progress <= 0) { unitRow(g, r, items[i], ms); continue; }
    uint32_t light = ON;
    if (items[i].state == BOOT_NONE) light = MID;
    if (items[i].state == BOOT_ERROR) light = RED;
    closeUnit(g, r, light, progress);
  }
  bar(g, between(l.bar.x, front.bar.x), barY, between(l.barW, front.barW), FRONT_BAR_H, progress, color);
}
}  // namespace ui
