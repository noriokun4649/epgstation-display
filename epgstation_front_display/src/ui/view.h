#pragma once
// 画面の種類と、表示中の画面の状態
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "../model/state.h"

namespace ui {
enum Page { FRONT, RESERVES, STATUS, SETTINGS, RECORDED, ONAIR, TUNERS, CLOCK, TVTEST, PAGE_COUNT };
// メニューの並び順。設定は末尾
constexpr Page PAGE_ORDER[PAGE_COUNT] = {FRONT, RESERVES, RECORDED, ONAIR, TVTEST, TUNERS, STATUS, CLOCK, SETTINGS};
constexpr const char* PAGE_NAMES[PAGE_COUNT] = {"前面", "予約", "録画済み", "放送中", "TVTest", "チューナ", "システム", "時計", "設定"};
// 左右スワイプで回る画面の数。設定は上スワイプ専用
constexpr int SWIPE_COUNT = PAGE_COUNT - 1;
// 一覧にない画面
constexpr int MENU = PAGE_COUNT, WEB = PAGE_COUNT + 1, UPDATE = PAGE_COUNT + 2, INFO = PAGE_COUNT + 3, RESET = PAGE_COUNT + 4,
              CERTIFICATION = PAGE_COUNT + 5;
constexpr int INFO_COUNT = 24, INFO_CERTIFICATION = 2;  // 本体の情報の項目数と、技適の項目の位置
enum Button { B_NONE, B_PHONE, B_ROTATE, B_BRIGHT, B_SCROLL, B_UPDATE };

enum Key { KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_OK, KEY_BACK, KEY_COUNT };

// 指を離したあとの一覧の惰性。速さの単位は px/ms
struct Glide {
  float speed = 0, rest = 0;
  uint32_t last = 0;
  bool active() const { return speed != 0; }
  void grab(uint32_t ms) { speed = rest = 0; last = ms; }
  // 指の移動量からの速さの計算
  void track(int px, uint32_t ms) {
    constexpr float KEEP = 0.5f, MAX_SPEED = 3;
    const float now = (float)px / std::max<uint32_t>(ms - last, 1);
    speed = std::min(std::max(speed * KEEP + now * (1 - KEEP), -MAX_SPEED), MAX_SPEED);
    last = ms;
  }
  // 前回から進む量
  int advance(uint32_t ms) {
    constexpr float DECAY_MS = 325, STOP_SPEED = 0.03f;
    const float dt = ms - last;
    last = ms;
    rest += speed * dt;
    speed *= std::exp(-dt / DECAY_MS);
    if (std::fabs(speed) < STOP_SPEED) speed = 0;
    const int px = (int)rest;
    rest -= px;
    return px;
  }
};

struct View {
  int cursor = -1;   // メニューで選んでいるマス (-1 = なし)
  int page = FRONT;
  int back = FRONT;  // メニューや設定を閉じたときに戻る画面
  int backTop = 0, backShift = 0;  // 戻る画面の一覧の位置
  int top = 0;       // 一覧の先頭行
  int shift = 0;     // 先頭行が上に隠れている量 (px)
  bool confirming = false;  // 初期化の確認中
  bool scrolled = false;  // 開いた後に一覧を送ったか
  Glide glide;
  static constexpr int WIDE_ROWS = 3;
  int rows = WIDE_ROWS;  // 一覧の1画面の件数。向きに合わせて設定
  int band = BAND_GR;  // 放送中の一覧で選んだ種類
  int item = -1;     // 手動で選んだ番組。録画中、視聴中の順の通し番号 (-1 = 自動切替)
  void turn(int d) {
    const int i = order(page);
    if (i == SWIPE_COUNT) close();
    else open(PAGE_ORDER[(i + d + SWIPE_COUNT) % SWIPE_COUNT]);
  }
  // 左右スワイプでの順番。対象外の画面はSWIPE_COUNT
  static int order(int p) { return std::find(PAGE_ORDER, PAGE_ORDER + SWIPE_COUNT, p) - PAGE_ORDER; }
  // メニューや設定を閉じて、元の画面を表示
  void close() {
    open(back);
    top = backTop;
    shift = backShift;
    scrolled = top > 0 || shift > 0;
  }
  // 上下スワイプ (d: 1 = 下から上、-1 = 上から下)。メニューと設定は、開いたときと逆向きで終了
  // 一覧の途中ではスクロール、画面の端からは常に設定かメニュー
  // 送った後の一覧では、勢い余って開くのを防ぐため、画面の端からのみ
  void swipe(int d, const State& s, bool edge) {
    if (page == MENU) { if (d > 0) close(); return; }
    if (page == INFO && !edge && canScroll(d, s)) { scroll(d, s); return; }
    if (page == SETTINGS || page == WEB || page == UPDATE || page == INFO || page == RESET || page == CERTIFICATION) {
      if (d < 0 && (edge || !scrolled)) close();
      return;
    }
    if (canScroll(d, s) && !edge) scroll(d, s);
    else if (scrolled && !edge) return;
    else if (d > 0) open(SETTINGS);
    else open(MENU);
  }
  bool canScroll(int d, const State& s) const {
    if (d < 0) return top > 0 || shift > 0;
    return top < listSize(s) - rows;
  }
  // 一覧のpx単位の移動。端に着いたらfalse
  bool drag(int px, const State& s, int rowH) {
    const int last = std::max(listSize(s) - rows, 0) * rowH, to = top * rowH + shift + px;
    const int at = std::min(std::max(to, 0), last);
    scrolled = true;
    top = at / rowH;
    shift = at % rowH;
    return at == to;
  }
  int listSize(const State& s) const {
    if (page == RESERVES) return s.reserves.size();
    if (page == RECORDED) return s.recorded.size();
    if (page == ONAIR) return s.onAir[shownBand(s)].size();
    if (page == STATUS) return s.disks.size();
    if (page == INFO) return INFO_COUNT;
    return 0;
  }
  // 表示する放送の種類。選んだ種類に番組がなければ、番組のある最初の種類
  int shownBand(const State& s) const {
    if (!s.onAir[band].empty()) return band;
    for (int i = 0; i < BAND_COUNT; ++i) if (!s.onAir[i].empty()) return i;
    return band;
  }
  void selectBand(int next) {
    band = next;
    top = shift = 0;
    scrolled = false;
    glide = Glide();
  }
  void scroll(int d, const State& s) {
    if (page == FRONT) { step(d, s); return; }
    const int last = listSize(s) - rows;
    // 上に戻るときは、隠れている先頭行も1行分
    if (d < 0 && shift > 0) ++top;
    shift = 0;
    scrolled = true;
    glide = Glide();
    top += d * rows;
    if (top > last) top = last;
    if (top < 0) top = 0;
  }
  // 前面の番組の手動切替。端の次は自動切替
  void step(int d, const State& s) {
    const int count = (int)(s.recs.size() + s.watches.size());
    if (count <= 1) return;
    item += d;
    if (item >= count) item = -1;
    if (item < -1) item = count - 1;
  }
  void open(int p) {
    if (order(page) < SWIPE_COUNT) { back = page; backTop = top; backShift = shift; }
    page = p;
    top = shift = 0;
    scrolled = confirming = false;
    glide = Glide();
    cursor = -1;
  }

  static int menuColumns(bool portrait) {
    constexpr int WIDE = 3, TALL = 2;
    if (portrait) return TALL;
    return WIDE;
  }
  // リモコンのキー。メニューではカーソルの移動、それ以外では画面の移動とスクロール
  void key(Key k, const State& s, bool portrait) {
    if (k == KEY_BACK) { open(FRONT); return; }
    if (page == MENU) {
      const int columns = menuColumns(portrait);
      if (cursor < 0) cursor = 0;
      if (k == KEY_OK) { open(PAGE_ORDER[cursor]); return; }
      int move = 0;
      if (k == KEY_LEFT) move = -1;
      if (k == KEY_RIGHT) move = 1;
      if (k == KEY_UP) move = -columns;
      if (k == KEY_DOWN) move = columns;
      cursor = (cursor + move + PAGE_COUNT) % PAGE_COUNT;
      return;
    }
    if (k == KEY_LEFT) turn(-1);
    if (k == KEY_RIGHT) turn(1);
    if (k == KEY_UP) scroll(-1, s);
    if (k == KEY_DOWN) scroll(1, s);
    if (k == KEY_OK) {
      const int now = std::find(PAGE_ORDER, PAGE_ORDER + PAGE_COUNT, page) - PAGE_ORDER;
      open(MENU);
      cursor = now % PAGE_COUNT;
    }
  }
};
}  // namespace ui
