#pragma once
// 設定モードの画面
#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>
#include "../../font/font.h"
#include "../base.h"
#include "../qr.h"
#include "../seg14.h"
#include "../unit.h"
#include "../title.h"

namespace ui {
struct PortalState {
  std::string ssid, pass;
  bool scanning = true;    // 周囲のWi-Fiの検索中
  bool phone = false;      // スマホがつながっているか
  bool canCancel = false;
  float closing = 0;       // 各部を閉じる割合 (0〜1)
  float reveal = 1;        // QRを左上から表示した割合 (0〜1)
};

// panelは、QR以外の描き直す範囲
struct PortalLayout { TitlePlace title; Rect panel, unit; int unitPitch; Point text; int line2, line3, hint1, hint2; };
inline const PortalLayout& portalLayout(bool portrait) {
  static constexpr PortalLayout WIDE = {
    .title = {.x = 174, .y = 6, .w = 22, .h = 32, .pitch = 28}, .panel = {168, 0, 152, 172},
    .unit = {174, 45, 138, 17}, .unitPitch = 19, .text = {176, 85}, .line2 = 18, .line3 = 35, .hint1 = 54, .hint2 = 70};
  static constexpr PortalLayout TALL = {
    .title = {.x = 46, .y = 1, .w = 12, .h = 16, .pitch = 17}, .panel = {0, 180, 172, 140},
    .unit = {10, 184, 152, 18}, .unitPitch = 20, .text = {10, 227}, .line2 = 20, .line3 = 37, .hint1 = 58, .hint2 = 76};
  if (portrait) return TALL;
  return WIDE;
}

// スマホがつながるまではWi-FiのQR、つながった後は設定ページのQR。QRの描画は重いため、fullのときだけ実行
inline void portal(LGFX_Sprite& g, const PortalState& s, uint32_t ms, bool full) {
  constexpr const char* TITLE = "SETUP";
  const PortalLayout& l = portalLayout(tall(g));
  const Rect q = qrRect(tall(g));
  if (full) g.fillScreen(BG); else g.fillRect(l.panel.x, l.panel.y, l.panel.w, l.panel.h, BG);
  if (s.scanning) {
    constexpr const char* LABEL = "SCANNING NETWORKS";
    constexpr int LABEL_W = 17 * DOT_W;
    const uint32_t color = unitBody(g, q, BOOT_RUN, ms);
    dotText(g, LABEL, q.x + (q.w - LABEL_W) / 2, q.y + (q.h - DOT_H * DOT_TALL) / 2, color, DOT_TALL);
  } else if (full) {
    std::string code = "WIFI:T:WPA;S:" + s.ssid + ";P:" + s.pass + ";;";
    if (s.phone) code = "http://192.168.4.1/";
    drawQr(g, code);
    revealQr(g, s.reveal);
  }
  seg14::text(g, l.title.x, l.title.y, l.title.w, l.title.h, l.title.pitch, TITLE, TITLE_CELLS, ON, OFF);

  BootItem connect{"CONNECT", "STANDBY", BOOT_WAIT}, config{"CONFIG", "STANDBY", BOOT_WAIT};
  if (!s.scanning) connect = {"CONNECT", "WAITING", BOOT_RUN};
  if (s.phone) {
    connect = {"CONNECT", "LINKED", BOOT_OK};
    config = {"CONFIG", "WAITING", BOOT_RUN};
  }
  Rect unit = l.unit;
  for (const BootItem* item : {&connect, &config}) {
    if (s.closing > 0) closeUnit(g, unit, colorIf(item->state == BOOT_OK, ON, MID), s.closing);
    else unitRow(g, unit, *item, ms);
    unit.y += l.unitPitch;
  }
  if (s.closing > 0) return;

  // 画面を暗くしても読めるよう、文字は明るい色のみ
  const int x = l.text.x, y = l.text.y;
  const auto line = [&](int dy, uint32_t color, const char* text) {
    g.setFont(&font16);
    g.setTextDatum(lgfx::top_left);
    g.setTextColor(color);
    g.drawString(text, x, y + dy);
  };
  if (s.scanning) { line(0, AMBER, "Wi-Fiを検索中"); return; }
  if (s.phone) {
    line(0, AMBER, "設定を入力");
    dotText(g, "HTTP://192.168.4.1", x, y + l.line2, WHITE, DOT_TALL);
    line(l.line3, WHITE, "QRからも開けます");
  } else {
    line(0, AMBER, "スマホでQRを読む");
    dotText(g, "SSID " + s.ssid, x, y + l.line2, WHITE, DOT_TALL);
    dotText(g, "PASS " + s.pass, x, y + l.line3, WHITE, DOT_TALL);
  }
  line(l.hint1, ON, "タップ:明るさ");
  if (s.canCancel) line(l.hint2, ON, "長押し:中止");
}
}  // namespace ui
