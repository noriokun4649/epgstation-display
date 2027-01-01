#pragma once
// ブラウザでの設定の案内と、確認番号
#include <LovyanGFX.hpp>
#include <algorithm>
#include <cstdint>
#include <string>
#include "../../font/font.h"
#include "../base.h"
#include "../qr.h"
#include "../seg14.h"
#include "../unit.h"
#include "../units.h"
#include "portal.h"

namespace ui {
// 案内の画面を開いてからの時間の管理
class WebIntro {
  uint32_t openedAt_ = 0;
  bool open_ = false;

 public:
  void close() { open_ = false; }
  uint32_t elapsed(uint32_t ms) {
    if (!open_) { open_ = true; openedAt_ = ms; }
    return ms - openedAt_;
  }
};
inline WebIntro webIntro;
constexpr uint32_t WEB_OPEN_MS = 1400;  // すべて出そろうまでの時間

inline Rect wifiButton(bool portrait) {
  constexpr Rect WIDE = {174, 124, 138, 40}, TALL = {10, 270, 152, 40};
  if (portrait) return TALL;
  return WIDE;
}

// ブラウザで設定するための案内。セットアップの画面と同じ骨組みで、各部を順番に表示 (passed: 開いてからの時間)
inline void webGuide(LGFX_Sprite& g, const std::string& ip, bool online, uint32_t ms, float passed) {
  constexpr int UNITS = 2;
  constexpr uint32_t TYPE_AT_MS = 500, TYPE_MS = 30, BUTTON_AT_MS = 900;
  const PortalLayout& l = portalLayout(tall(g));
  if (passed < WEB_OPEN_MS) moving = true;
  const std::string url = "http://" + ip + "/";
  if (online) {
    drawQr(g, url);
    revealQr(g, passed / WEB_OPEN_MS);
  } else {
    constexpr const char* LABEL = "NO NETWORK";
    constexpr int LABEL_W = 10 * DOT_W;
    const Rect q = qrRect(tall(g));
    unitFrame(g, q, RED, false);
    dotText(g, LABEL, q.x + (q.w - LABEL_W) / 2, q.y + (q.h - DOT_H * DOT_TALL) / 2, RED, DOT_TALL);
  }
  seg14::text(g, l.title.x, l.title.y, l.title.w, l.title.h, l.title.pitch, "WEB", TITLE_CELLS, ON, OFF);

  BootItem units[UNITS] = {{"WI-FI", "ONLINE", BOOT_OK}, {"REMOTE", "READY", BOOT_OK}};
  if (!online) {
    units[0] = {"WI-FI", "OFFLINE", BOOT_ERROR};
    units[1] = {"REMOTE", "STANDBY", BOOT_WAIT};
  }
  for (int i = 0; i < UNITS; ++i) {
    const Rect r = {l.unit.x, l.unit.y + i * l.unitPitch, l.unit.w, l.unit.h};
    const float opened = (passed - i * UNIT_CLOSE_STEP_MS) / UNIT_CLOSE_MS;
    if (opened < 1) openUnit(g, r, opened); else unitRow(g, r, units[i], ms);
  }

  g.setFont(&font16);
  g.setTextDatum(lgfx::top_left);
  g.setTextColor(AMBER);
  g.drawString("ブラウザで設定", l.text.x, l.text.y);
  const size_t typed = std::max(passed - TYPE_AT_MS, 0.f) / TYPE_MS;
  if (online) dotText(g, url.substr(0, typed), l.text.x, l.text.y + l.line2, WHITE, DOT_TALL);

  const Rect b = wifiButton(tall(g));
  const float opened = (passed - BUTTON_AT_MS) / UNIT_CLOSE_MS;
  if (opened < 1) { openUnit(g, b, opened); return; }
  unitFrame(g, b, ON, false);
  g.setFont(&font16);
  g.setTextDatum(lgfx::middle_center);
  g.setTextColor(ON);
  g.drawString("Wi-Fi再設定", b.x + b.w / 2, b.y + b.h / 2);
}

// ブラウザの登録に使う確認番号
inline void code(LGFX_Sprite& g, const std::string& digits) {
  constexpr int CELLS = 6, W = 20, H = 40, PITCH = 26, TITLE_DY = 44, NOTE_DY = 36;
  const int cx = g.width() / 2, cy = g.height() / 2;
  g.fillScreen(BG);
  seg14::text(g, cx - (PITCH * CELLS - (PITCH - W)) / 2, cy - H / 2, W, H, PITCH, digits.c_str(), CELLS, ON, OFF);
  g.setFont(&font16);
  g.setTextDatum(lgfx::middle_center);
  g.setTextColor(AMBER); g.drawString("ブラウザの確認番号", cx, cy - TITLE_DY);
  g.setTextColor(MID);   g.drawString("3分間有効です", cx, cy + NOTE_DY);
}
}  // namespace ui
