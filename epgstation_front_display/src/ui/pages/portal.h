#pragma once
// 設定モードの画面
#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>
#include "../../font/font.h"
#include "../base.h"
#include "../qr.h"

namespace ui {
// 設定モードの画面。スマホがつながるまではWi-FiのQR、つながった後は設定ページのQR
struct PortalLayout { Point text; int hintY; const char* hint; };
inline void portal(LGFX_Sprite& g, const std::string& ssid, const std::string& pass, bool phone, bool saved,
                   bool canCancel) {
  constexpr PortalLayout WIDE = {.text = {176, 8}, .hintY = 100, .hint = "タップ:明るさ"};
  constexpr PortalLayout TALL = {.text = {10, 186}, .hintY = 268, .hint = "タップ:明るさ変更"};
  constexpr int SAVED_DY = 10, LINE1 = 22, LINE2 = 40, LINE3 = 58, ADDRESS = 62, HINT_LINE = 20;
  constexpr size_t SSID_CHARS = 13;  // 横画面の1行に入る文字数
  const bool T = tall(g);
  g.fillScreen(BG);
  g.setFont(&font16);
  if (saved) {
    g.setTextDatum(lgfx::middle_center); g.setTextColor(WHITE);
    g.drawString("保存しました", g.width() / 2, g.height() / 2 - SAVED_DY);
    g.drawString("再起動します", g.width() / 2, g.height() / 2 + SAVED_DY);
    return;
  }
  std::string code = "WIFI:T:WPA;S:" + ssid + ";P:" + pass + ";;";
  const char* step = "1/2 スマホで読む";
  if (phone) { code = "http://192.168.4.1/"; step = "2/2 設定を入力"; }
  drawQr(g, code);

  // 画面を暗くしても読めるよう、文字は明るい色のみ
  PortalLayout l = WIDE;
  if (T) l = TALL;
  g.setTextDatum(lgfx::top_left);
  const auto line = [&](int y, uint32_t c, const std::string& t) { g.setTextColor(c); g.drawString(t.c_str(), l.text.x, y); };
  const int y = l.text.y;
  line(y, AMBER, step);
  if (phone) {
    line(y + LINE1, WHITE, "開かなければ");
    line(y + LINE2, WHITE, "このQRを読む");
    line(y + ADDRESS, ON, "192.168.4.1");
  } else if (T) {
    line(y + LINE1, WHITE, ssid);
    line(y + LINE2, WHITE, "PW " + pass);
  } else {
    line(y + LINE1, WHITE, ssid.substr(0, SSID_CHARS));
    if (ssid.size() > SSID_CHARS) line(y + LINE2, WHITE, ssid.substr(SSID_CHARS));
    line(y + LINE3, WHITE, "PW " + pass);
  }
  line(l.hintY, ON, l.hint);
  if (canCancel) line(l.hintY + HINT_LINE, ON, "長押し:中止");
}
}  // namespace ui
