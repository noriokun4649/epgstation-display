#pragma once
// 設定画面のタブのうち、本体の情報と初期化
#include <LovyanGFX.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include "../../font/font.h"
#include "../../model/settings.h"
#include "../../model/state.h"
#include "../base.h"
#include "../certification.h"
#include "../format.h"
#include "../header.h"
#include "../list.h"
#include "../scroll.h"
#include "../tabs.h"
#include "../unit.h"
#include "../view.h"

namespace ui {
// 設定画面のタブと、開く画面
constexpr int SETTINGS_TABS = 3;
constexpr int SETTINGS_PAGES[SETTINGS_TABS] = {SETTINGS, INFO, RESET};
inline std::vector<Tab> settingsTabs(bool portrait) {
  if (portrait) return {{{10, 4, 43, 20}, "基本"}, {{55, 4, 43, 20}, "情報"}, {{100, 4, 62, 20}, "初期化"}};
  return {{{64, 2, 50, 20}, "基本"}, {{118, 2, 50, 20}, "情報"}, {{172, 2, 66, 20}, "初期化"}};
}
// 見出しと時刻の間にタブ。縦画面は幅が足りないため、タブのみ。clockは時刻の文字
inline void settingsHeader(LGFX_Sprite& g, int page, std::string clock) {
  const char* title = "設定";
  if (tall(g)) { title = ""; clock = ""; }
  header(g, title, clock);
  drawTabs(g, settingsTabs(tall(g)), std::find(SETTINGS_PAGES, SETTINGS_PAGES + SETTINGS_TABS, page) - SETTINGS_PAGES);
}

// 起動してからの時間
inline std::string uptimeText(uint32_t ms) {
  constexpr uint32_t MS_PER_MINUTE = 60000, MINUTES = 60, HOURS = 24;
  const uint32_t total = ms / MS_PER_MINUTE, hours = total / MINUTES;
  if (hours >= HOURS) return std::to_string(hours / HOURS) + "日" + std::to_string(hours % HOURS) + "時間";
  if (hours) return std::to_string(hours) + "時間" + std::to_string(total % MINUTES) + "分";
  return std::to_string(total) + "分";
}

// 内蔵メモリの容量
inline std::string memoryText(uint32_t bytes) {
  constexpr uint32_t KILO = 1024, MEGA = KILO * KILO, DIGIT = 10;
  if (bytes < MEGA) return std::to_string(bytes / KILO) + "KB";
  const uint32_t tenths = ((uint64_t)bytes * DIGIT + MEGA / 2) / MEGA;
  std::string text = std::to_string(tenths / DIGIT);
  if (tenths % DIGIT) text += "." + std::to_string(tenths % DIGIT);
  return text + "MB";
}

struct InfoItem { const char* name; std::string value; };
inline std::array<InfoItem, INFO_COUNT> infoItems(const State& s, const Settings& c, uint32_t ms) {
  constexpr const char* NONE = "－";
  constexpr uint32_t STORE_ENTRY_BYTES = 32;  // 設定の保存領域の1件の大きさ
  const Link& link = s.link;
  const Device& d = s.device;
  std::string signal = "未接続", ip = signal, mask = NONE, gateway = NONE, dns = NONE;
  if (s.wifi) {
    signal = std::to_string(s.rssi) + "dBm (CH" + std::to_string(link.wifiChannel) + ")";
    ip = link.ip;
    mask = link.mask;
    gateway = link.gateway;
    dns = link.dns;
  }
  std::string assign = "固定", mirakurun = c.mirakurun, card = "非対応";
  if (c.dhcp) assign = "自動 (DHCP)";
  if (mirakurun.empty()) mirakurun = "未設定";
  if (s.card == CARD_NONE) card = "なし";
  if (s.card == CARD_READY) card = "容量 " + cardSize(s.cardBytes);
  const auto used = [](uint32_t bytes, uint32_t total) { return "使用 " + memoryText(bytes) + " / " + memoryText(total); };
  return {{{"バージョン", d.version}, {"基板", d.board}, {"技適", d.certification}, {"稼働時間", uptimeText(ms)},
           {"内部の温度", std::to_string(s.chipTemp) + "℃"},
           {"Wi-Fi", link.ssid}, {"電波", signal}, {"IPの設定", assign}, {"IPアドレス", ip}, {"サブネット", mask},
           {"ゲートウェイ", gateway}, {"DNS", dns}, {"ホスト名", d.host}, {"Wi-Fi MAC", d.wifiMac}, {"BT MAC", d.btMac},
           {"時刻合わせ", d.timeServer}, {"EPGStation", c.epg}, {"Mirakurun", mirakurun},
           {"プログラム", used(d.program, d.programMax)}, {"フラッシュ", used(d.flash - d.flashUnused, d.flash)},
           {"設定の保存", used(d.storeUsed * STORE_ENTRY_BYTES, d.storeTotal * STORE_ENTRY_BYTES)},
           {"内蔵RAM", used(d.heap - d.heapFree, d.heap)},
           {"PSRAM", used(d.psram - d.psramFree, d.psram)}, {"SDカード", card}}};
}

// 本体の情報。横画面は項目名の右、縦画面は項目名の下に値
inline void info(LGFX_Sprite& g, const View& v, const State& s, const Settings& c, const std::string& clock, uint32_t ms) {
  constexpr int X = 10, LABEL_W = 104, VALUE_DY = 18, RIGHT = 12;
  const bool T = tall(g);
  const int W = g.width();
  const ListLayout l = infoLayout(T);
  const ListPos pos = listPos(v, INFO_COUNT, l.rows);
  const auto items = infoItems(s, c, ms);
  g.setFont(&font16);
  for (int i = 0; (i < l.rows || (i == l.rows && pos.shift > 0)) && pos.top + i < INFO_COUNT; ++i) {
    const InfoItem& item = items[pos.top + i];
    const int y = l.y0 + i * l.rowH - pos.shift;
    int x = X + LABEL_W, valueY = y;
    if (T) { x = X; valueY += VALUE_DY; }
    g.setTextDatum(lgfx::top_left);
    g.setTextColor(MID);
    g.drawString(item.name, X, y);
    marquee(g, item.value, x, valueY, W - RIGHT - x, TEXT_H, ms, ON);
  }
  // はみ出した行を隠した後で、タブを描画
  const int bottom = l.y0 + l.rows * l.rowH;
  g.fillRect(0, 0, W, l.y0, BG);
  g.fillRect(0, bottom, W, g.height() - bottom, BG);
  scrollBar(g, l, pos, INFO_COUNT);
  settingsHeader(g, INFO, clock);
}

// 技適マークと番号。搭載モジュールの表示と同じ内容を、枠の中に配置
inline void certification(LGFX_Sprite& g, const Device& d, const std::string& clock) {
  struct Layout { Rect card; Point mark; int size; NumberLayout number; };
  constexpr Layout WIDE = {
    .card = {8, 34, 304, 130}, .mark = {20, 69}, .size = 56,
    .number = {.at = {90, 83}, .boxW = 21, .h = 28, .gap = 8, .digitW = 15, .pitch = 18}};
  constexpr Layout TALL = {
    .card = {10, 38, 152, 270}, .mark = {54, 96}, .size = 64,
    .number = {.at = {17, 200}, .boxW = 16, .h = 24, .gap = 4, .digitW = 10, .pitch = 12}};
  constexpr int PAD_X = 10, PAD_Y = 8, LINE_DY = 21;
  constexpr const char* TITLE = "CERTIFICATION", *COUNTRY = "JAPAN";
  Layout l = WIDE;
  if (tall(g)) l = TALL;
  settingsHeader(g, INFO, clock);
  unitFrame(g, l.card, MID, false);
  const int left = l.card.x + PAD_X, right = l.card.x + l.card.w - PAD_X, bottom = l.card.y + l.card.h;
  const auto line = [&](const std::string& start, const std::string& end, int y) {
    dotText(g, start, left, y, MID);
    dotText(g, end, right - DOT_W * (int)end.size(), y, MID);
  };
  line(TITLE, COUNTRY, l.card.y + PAD_Y);
  g.drawFastHLine(left, l.card.y + LINE_DY, right - left, OFF);
  drawMark(g, l.mark.x, l.mark.y, l.size, ON);
  drawCertificationNumber(g, d.certificationNumber, l.number);
  g.drawFastHLine(left, bottom - LINE_DY, right - left, OFF);
  line("MODEL", dotAscii(d.board), bottom - PAD_Y - DOT_H);
}

// 初期化の画面のボタン。確認中は、最初のボタンと重なる位置が中止
struct ResetLayout { Rect start, cancel, erase; int textY, lines; };
inline const ResetLayout& resetLayout(bool portrait) {
  static constexpr ResetLayout WIDE = {
    .start = {8, 116, 304, 46}, .cancel = {8, 116, 196, 46}, .erase = {212, 116, 100, 46}, .textY = 36, .lines = 4};
  static constexpr ResetLayout TALL = {
    .start = {10, 246, 152, 50}, .cancel = {10, 246, 152, 50}, .erase = {10, 186, 152, 50}, .textY = 38, .lines = 7};
  if (portrait) return TALL;
  return WIDE;
}
enum ResetPress { RESET_NONE, RESET_START, RESET_CANCEL, RESET_ERASE };
inline ResetPress hitReset(int x, int y, bool portrait, bool confirming) {
  const ResetLayout& l = resetLayout(portrait);
  if (!confirming && l.start.has(x, y)) return RESET_START;
  if (confirming && l.cancel.has(x, y)) return RESET_CANCEL;
  if (confirming && l.erase.has(x, y)) return RESET_ERASE;
  return RESET_NONE;
}
inline void resetPage(LGFX_Sprite& g, bool confirming, const std::string& clock, uint32_t ms) {
  constexpr int X = 10;
  const ResetLayout& l = resetLayout(tall(g));
  settingsHeader(g, RESET, clock);
  const auto button = [&g](const Rect& r, const char* label, uint32_t color, bool filled) {
    unitFrame(g, r, color, filled);
    g.setFont(&font16);
    g.setTextDatum(lgfx::middle_center);
    g.setTextColor(colorIf(filled, BG, color));
    g.drawString(label, r.x + r.w / 2, r.y + r.h / 2);
  };
  std::string text = "Wi-Fi、接続先、表示の設定、ブラウザの登録、アップデート用の鍵をすべて消去します。";
  uint32_t color = ON;
  if (confirming) {
    text = "元に戻せません。消去すると、最初のセットアップから始まります。";
    color = RED;
  }
  g.setFont(&font16);
  wrapped(g, text, X, l.textY, g.width() - X * 2, TEXT_H, l.lines, ms, color);
  if (!confirming) { button(l.start, "初期化", RED, false); return; }
  button(l.cancel, "中止", ON, false);
  button(l.erase, "消去する", RED, true);
}
}  // namespace ui
