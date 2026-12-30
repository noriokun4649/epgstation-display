#pragma once
// アップデートの確認画面
#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>
#include "../../model/state.h"
#include "../../model/version.h"
#include "../base.h"
#include "../format.h"
#include "../header.h"
#include "../scroll.h"

namespace ui {
// インターネット上の新しい版の確認と更新
struct ReleaseLayout { Point current, latest; int valueRight, valueDy, messageY; Rect button; };
constexpr ReleaseLayout RELEASE_WIDE = {
  .current = {16, 34}, .latest = {16, 58}, .valueRight = 304, .valueDy = 0, .messageY = 88, .button = {8, 116, 304, 48}};
constexpr ReleaseLayout RELEASE_TALL = {
  .current = {12, 40}, .latest = {12, 92}, .valueRight = 160, .valueDy = 20, .messageY = 156, .button = {8, 226, 156, 60}};
inline const ReleaseLayout& releaseLayout(bool portrait) {
  if (portrait) return RELEASE_TALL;
  return RELEASE_WIDE;
}
inline std::string releaseMessage(const Release& r, bool timeOk) {
  if (r.state == RELEASE_CHECKING) return "アップデートを確認しています";
  if (r.state == RELEASE_ERROR) return r.error;
  if (r.state == RELEASE_FOUND) {
    constexpr int DIGIT = 10, TENTH_MB = 100000;
    const int tenths = (r.size + TENTH_MB / 2) / TENTH_MB;
    return "アップデートがあります (" + std::to_string(tenths / DIGIT) + "." + std::to_string(tenths % DIGIT) + "MB)";
  }
  if (r.state != RELEASE_LATEST) return "未確認";
  std::string text = "最新の状態です";
  if (timeOk) text += " (" + hhmm(r.checkedAt) + "確認)";
  return text;
}
inline void releasePage(LGFX_Sprite& g, const Release& r, bool timeOk, uint32_t ms) {
  constexpr int RADIUS = 8;
  const ReleaseLayout& l = releaseLayout(tall(g));
  const bool found = r.state == RELEASE_FOUND, checking = r.state == RELEASE_CHECKING;
  header(g, "アップデート", "");
  const auto line = [&](Point p, const char* label, const std::string& value, uint32_t color) {
    g.setTextDatum(lgfx::top_left);  g.setTextColor(MID);   g.drawString(label, p.x, p.y);
    g.setTextDatum(lgfx::top_right); g.setTextColor(color); g.drawString(value.c_str(), l.valueRight, p.y + l.valueDy);
  };
  std::string latest = "－";
  if (found || r.state == RELEASE_LATEST) latest = "v" + r.version;
  line(l.current, "現在のバージョン", std::string("v") + APP_VERSION, ON);
  line(l.latest, "最新バージョン", latest, colorIf(found, AMBER, ON));
  uint32_t color = MID;
  if (r.state == RELEASE_ERROR) color = RED;
  if (found) color = AMBER;
  marquee(g, releaseMessage(r, timeOk), l.current.x, l.messageY, l.valueRight - l.current.x, TEXT_H, ms, color);

  const Rect& b = l.button;
  const char* label = "アップデートを確認";
  uint32_t text = colorIf(checking, MID, ON);
  if (checking) label = "確認中…";
  if (found) {
    label = "アップデート開始";
    text = BG;
    g.fillRoundRect(b.x, b.y, b.w, b.h, RADIUS, AMBER);
  } else {
    g.drawRoundRect(b.x, b.y, b.w, b.h, RADIUS, text);
  }
  g.setTextDatum(lgfx::middle_center);
  g.setTextColor(text);
  g.drawString(label, b.x + b.w / 2, b.y + b.h / 2);
}
}  // namespace ui
