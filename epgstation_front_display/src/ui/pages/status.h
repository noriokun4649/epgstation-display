#pragma once
// システム画面
#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>
#include "../../font/font.h"
#include "../../model/state.h"
#include "../../model/version.h"
#include "../bar.h"
#include "../base.h"
#include "../format.h"
#include "../header.h"
#include "../list.h"
#include "../scroll.h"
#include "../view.h"

namespace ui {
// 録画できる時間の目安。地上波 (約17Mbps) をそのまま録画した場合
inline std::string recordable(int64_t bytes) {
  constexpr int64_t BYTES_PER_HOUR = 7650000000LL;
  return "約" + std::to_string(bytes / BYTES_PER_HOUR) + "時間";
}

inline std::string countText(int n) {
  if (!n) return "なし";
  return std::to_string(n) + "件";
}

struct StatusLayout { int spaceDy, textX, encodeY, conflictY; };
inline void status(LGFX_Sprite& g, const View& v, const State& s, const std::string& ip, uint32_t ms) {
  constexpr StatusLayout WIDE = {.spaceDy = 0, .textX = 16, .encodeY = 126, .conflictY = 146};
  constexpr StatusLayout TALL = {.spaceDy = 18, .textX = 10, .encodeY = 210, .conflictY = 230};
  constexpr int X = 8, GAP = 8, BAR_DY = 18, BAR_H = 7;
  constexpr int TALL_SIGNAL_Y = 250, TALL_CARD_Y = 270, TALL_IP_Y = 294;
  const bool T = tall(g);
  const int W = g.width();
  StatusLayout l = WIDE;
  if (T) l = TALL;
  const std::string version = std::string("v") + APP_VERSION;
  const ListLayout disks = diskLayout(T);
  const int n = s.disks.size();
  const ListPos pos = listPos(v, n, disks.rows);
  g.setFont(&font16);
  for (int i = 0; (i < disks.rows || (i == disks.rows && pos.shift > 0)) && pos.top + i < n; ++i) {
    const int index = pos.top + i, y = disks.y0 + i * disks.rowH - pos.shift;
    const Disk& d = s.disks[index];
    const bool low = d.avail < s.diskWarnBytes;
    const int spaceY = y + l.spaceDy;
    const std::string space = "空き " + size(d.avail) + "/" + size(d.total);
    int nameW = W - X * 2;
    if (!T) nameW -= g.textWidth(space.c_str()) + GAP;
    marquee(g, d.name + " " + recordable(d.avail), X, y, nameW, TEXT_H, ms, ON);
    g.setTextDatum(lgfx::top_right);
    g.setTextColor(colorIf(low, RED, ON));
    g.drawString(space.c_str(), W - X, spaceY);
    float used = 0;
    if (d.total) used = 1.f - (float)d.avail / d.total;
    growingBar(g, DISK_BARS + index, X, spaceY + BAR_DY, W - X * 2, BAR_H, used, colorIf(low, RED, MID), ms);
  }
  // はみ出した行を隠した後で、残りの項目を描画
  g.fillRect(0, 0, W, disks.y0, BG);
  g.fillRect(0, l.encodeY, W, g.height() - l.encodeY, BG);
  scrollBar(g, disks, pos, n);
  if (T) header(g, "システム", version);
  else header(g, ("システム " + version).c_str(), ip);
  if (T) {
    g.setTextDatum(lgfx::top_center); g.setTextColor(MID);
    g.drawString(ip.c_str(), W / 2, TALL_IP_Y);
  }
  g.setTextDatum(lgfx::top_left);
  g.setTextColor(colorIf(s.encoding, ON, MID));
  std::string encode = "エンコード: ";
  if (T) encode = "変換: ";
  encode += countText(s.encoding);
  if (s.encoding && s.encodePercent >= 0) encode += "  " + std::to_string(s.encodePercent) + "%";
  g.drawString(encode.c_str(), l.textX, l.encodeY);
  g.setTextColor(colorIf(s.conflicts, RED, MID));
  g.drawString(("予約の競合: " + countText(s.conflicts)).c_str(), l.textX, l.conflictY);
  std::string card;
  if (s.card == CARD_NONE) card = "SD なし";
  if (s.card == CARD_READY) card = "SD " + cardSize(s.cardBytes);
  if (T) {
    g.setTextColor(colorIf(s.card == CARD_READY, ON, MID));
    g.drawString(card.c_str(), l.textX, TALL_CARD_Y);
  }
  if (!s.rssi) return;
  const std::string signal = "Wi-Fi " + std::to_string(s.rssi) + "dBm", temp = std::to_string(s.chipTemp) + "℃";
  g.setTextColor(MID);
  if (T) { g.drawString((signal + " " + temp).c_str(), l.textX, TALL_SIGNAL_Y); return; }
  g.setTextDatum(lgfx::top_right);
  g.drawString(signal.c_str(), W - l.textX, l.encodeY);
  if (!card.empty()) card += " ";
  g.drawString((card + "温度 " + temp).c_str(), W - l.textX, l.conflictY);
}
}  // namespace ui
