#pragma once
// 設定画面
#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>
#include "../../model/settings.h"
#include "../../model/state.h"
#include "../../model/version.h"
#include "../base.h"
#include "../header.h"
#include "../view.h"
#include "info.h"

namespace ui {
inline Button hitSettings(int x, int y, bool portrait) {
  // 境界はボタンの間の中央
  if (portrait) {
    constexpr int TOP = 28, ROTATE_Y = 89, SCROLL_Y = 147, BRIGHT_Y = 205, BOTTOM = 264;
    if (y < TOP || y >= BOTTOM) return B_NONE;
    if (y < ROTATE_Y) return B_PHONE;
    if (y < SCROLL_Y) return B_ROTATE;
    if (y < BRIGHT_Y) return B_SCROLL;
    constexpr int UPDATE_X = 86;
    if (x < UPDATE_X) return B_BRIGHT;
    return B_UPDATE;
  }
  constexpr int TOP = 26, LOWER_Y = 84, BOTTOM = 138, SCROLL_X = 108, BRIGHT_X = 212;
  if (y < TOP || y >= BOTTOM) return B_NONE;
  if (y < LOWER_Y) {
    if (x < BRIGHT_X) return B_PHONE;
    return B_UPDATE;
  }
  if (x < SCROLL_X) return B_ROTATE;
  if (x < BRIGHT_X) return B_SCROLL;
  return B_BRIGHT;
}

// addressとstateは、ボタンの下のIPアドレスと、電波と温度の位置
struct SettingsLayout { Rect phone, rotate, scroll, bright, update; Point address, state; lgfx::textdatum_t stateDatum; const char* phoneLabel; };
constexpr SettingsLayout SETTINGS_WIDE = {
  .phone = {8, 30, 200, 50}, .rotate = {8, 87, 96, 48}, .scroll = {112, 87, 96, 48}, .bright = {216, 87, 96, 48},
  .update = {216, 30, 96, 50}, .address = {16, 146}, .state = {304, 146}, .stateDatum = lgfx::top_right, .phoneLabel = "ブラウザで設定する"};
constexpr SettingsLayout SETTINGS_TALL = {
  .phone = {8, 34, 156, 52}, .rotate = {8, 92, 156, 52}, .scroll = {8, 150, 156, 52}, .bright = {8, 208, 74, 52},
  .update = {90, 208, 74, 52}, .address = {10, 270}, .state = {10, 291}, .stateDatum = lgfx::top_left, .phoneLabel = "ブラウザで設定"};

inline std::string brightnessText(int brightness) {
  constexpr int MAX_LEVEL = 255, FULL = 100;
  return std::to_string((brightness * FULL + MAX_LEVEL / 2) / MAX_LEVEL) + "%";
}

inline void labeledButton(LGFX_Sprite& g, const Rect& r, const char* label, const char* value, uint32_t valueColor = MID) {
  constexpr int RADIUS = 6, DY = 10;
  const int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
  g.drawRoundRect(r.x, r.y, r.w, r.h, RADIUS, ON);
  g.setTextDatum(lgfx::middle_center);
  g.setTextColor(ON);         g.drawString(label, cx, cy - DY);
  g.setTextColor(valueColor); g.drawString(value, cx, cy + DY);
}

inline void settings(LGFX_Sprite& g, const Settings& c, const State& s, const std::string& clock) {
  static constexpr const char* DIRECTIONS[] = {"縦", "横", "縦 (逆さ)", "横 (逆さ)"};
  static constexpr const char* SCROLLS[SCROLL_COUNT] = {"自動", "横", "縦"};
  const bool T = tall(g);
  SettingsLayout l = SETTINGS_WIDE;
  if (T) l = SETTINGS_TALL;
  settingsHeader(g, SETTINGS, clock);
  const auto button = [&g](const Rect& r, const char* label, const char* value) { labeledButton(g, r, label, value); };
  button(l.phone, l.phoneLabel, "QRを表示");
  button(l.rotate, "画面の向き", DIRECTIONS[c.rot & LAST_ROTATION]);
  button(l.scroll, "スクロール", SCROLLS[c.scroll]);
  button(l.bright, "明るさ", brightnessText(c.brightness).c_str());
  const bool found = s.release.state == RELEASE_FOUND;
  std::string version = std::string("v") + APP_VERSION;
  if (found) version = "利用可能";
  labeledButton(g, l.update, "更新", version.c_str(), colorIf(found, AMBER, MID));
  std::string address = "Wi-Fi未接続", state = std::to_string(s.chipTemp) + "℃";
  if (s.wifi) {
    address = "IP " + s.link.ip;
    state = std::to_string(s.rssi) + "dBm  " + state;
  }
  g.setTextColor(MID);
  g.setTextDatum(lgfx::top_left);
  g.drawString(address.c_str(), l.address.x, l.address.y);
  g.setTextDatum(l.stateDatum);
  g.drawString(state.c_str(), l.state.x, l.state.y);
}
}  // namespace ui
