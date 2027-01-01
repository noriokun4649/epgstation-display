#pragma once
// 前面の配置。起動とアップデートの画面でも、同じ位置を使用
#include "base.h"
#include "digits.h"
#include "title.h"

namespace ui {
constexpr int FRONT_BAR_H = 12;
// 前面の配置
struct FrontLayout {
  Point rec, recCount, watch, reserve, encode, warn, epg, wifi, card;
  Point channel;
  int channelPitch;
  Point clock, bar;
  int barW;
  Point right;
  int tunerY;
  Point disk;
};
constexpr FrontLayout FRONT_WIDE = {
  .rec = {16, 5}, .recCount = {65, 5}, .watch = {86, 5}, .reserve = {123, 5},
  .encode = {160, 5}, .warn = {197, 5}, .epg = {255, 5}, .wifi = {281, 5}, .card = {236, 5},
  .channel = {8, 28}, .channelPitch = SEG_PITCH, .clock = {184, 28},
  .bar = {8, 119}, .barW = 210, .right = {312, 117}, .tunerY = 142, .disk = {304, 143}};
constexpr FrontLayout FRONT_TALL = {
  .rec = {22, 7}, .recCount = {72, 7}, .watch = {93, 7}, .reserve = {10, 28},
  .encode = {50, 28}, .warn = {130, 7}, .epg = {109, 28}, .wifi = {135, 28}, .card = {90, 28},
  .channel = {12, 52}, .channelPitch = 31, .clock = {23, 106},
  .bar = {10, 239}, .barW = 154, .right = {162, 255}, .tunerY = 276, .disk = {86, 298}};
inline const FrontLayout& frontLayout(bool portrait) {
  if (portrait) return FRONT_TALL;
  return FRONT_WIDE;
}

// 前面の局番号と同じ、見出しの位置
inline TitlePlace headline(bool portrait) {
  const FrontLayout& l = frontLayout(portrait);
  return {l.channel.x, l.channel.y, SEG_W, SEG_H, l.channelPitch};
}
}  // namespace ui
