// EPGStation フロントディスプレイ。対応ボードは src/device/board.h
#include <Arduino.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "src/app/boot.h"
#include "src/app/card.h"
#include "src/app/connecting.h"
#include "src/app/device_info.h"
#include "src/app/input.h"
#include "src/app/notices.h"
#include "src/app/restart.h"
#include "src/app/screen.h"
#include "src/app/setup_hold.h"
#include "src/app/setup_mode.h"
#include "src/app/update.h"
#include "src/model/stamp.h"
#include "src/network/fetch.h"
#include "src/network/tvlink.h"
#include "src/network/web.h"

static constexpr int HTTP_PORT = 80;
static constexpr uint32_t LOOP_MS = 10;

void setup() {
  constexpr uint32_t BAUD = 115200;
  constexpr int COLOR_BITS = 16, ERROR_X = 10, ERROR_Y = 10;
  Serial.begin(BAUD);
  for (const ButtonPin& b : buttons) b.begin();
  if (board::SD_CS >= 0) {
    digitalWrite(board::SD_CS, HIGH);
    pinMode(board::SD_CS, OUTPUT);
    digitalWrite(board::SD_CS, HIGH);
  }
  lock_ = xSemaphoreCreateMutex();

  lcd.init();
  cfg = store::load();
  canvas.setColorDepth(COLOR_BITS);
  canvas.setPsram(true);
  if (!applyRotation()) {
    lcd.fillScreen(TFT_RED);
    lcd.setBrightness(cfg.brightness);
    lcd.drawString("PSRAM ERROR", ERROR_X, ERROR_Y);
    halt();
  }
  wakeDisplay();
  if (store::takeSetupRequest() || !cfg.ready()) {  // 設定モードでは検査を省略
    touch.begin();
    btMemRelease(BT_MODE_BTDM);
    runSetup();  // 復帰なし
  }
  bootSequence();

  // 番組情報が増えても内蔵RAMを圧迫しないよう、大きめの確保はPSRAMへ
  constexpr size_t PSRAM_MIN_BYTES = 64;
  heap_caps_malloc_extmem_enable(PSRAM_MIN_BYTES);
  if (!cfg.tvtest.empty()) {
    constexpr int QUEUE_LENGTH = 8, STACK_BYTES = 12288;
    sharedTv.enabled = true;
    ++tvVersion;
    tvQueue = xQueueCreate(QUEUE_LENGTH, sizeof(tvtest::Command));
    xTaskCreatePinnedToCore(tvTask, "tv", STACK_BYTES, nullptr, 1, nullptr, 0);
  }
  constexpr int NET_STACK_BYTES = 16384;
  xTaskCreatePinnedToCore(netTask, "net", NET_STACK_BYTES, nullptr, 1, &netHandle, 0);
  startCardWatch();
}

// 設定ページと書き込みの受付。Wi-Fiの接続後に開始
static WebServer server(HTTP_PORT);

static void serveWeb(ota::Updater& updater, WebUi& web) {
  static bool started = false;
  if (!started && WiFi.status() == WL_CONNECTED) {
    static const char* headers[] = {"Cookie", "X-Digest", "X-Auth"};
    server.collectHeaders(headers, sizeof headers / sizeof headers[0]);
    updater.start(cfg.ota);
    web.start();
    server.begin();
    MDNS.begin(ota::HOST);
    MDNS.addService("http", "tcp", HTTP_PORT);
    started = true;
  }
  if (started) server.handleClient();
  updater.loop();
  web.loop();
}

static void pressSetting(ui::Button b, ui::View& view) {
  if (b == ui::B_PHONE) {
    if (WiFi.status() != WL_CONNECTED) enterSetup({});
    view.open(ui::WEB);
    return;
  }
  if (b == ui::B_UPDATE) {
    view.open(ui::UPDATE);
    return;
  }
  if (b == ui::B_ROTATE) {  // 横 → 縦 → 横(逆さ) → 縦(逆さ)
    cfg.rot = (cfg.rot + LAST_ROTATION) & LAST_ROTATION;
    applyRotation();
  }
  if (b == ui::B_SCROLL) cfg.scroll = (cfg.scroll + 1) % SCROLL_COUNT;
  if (b == ui::B_BRIGHT) raiseBrightness();
  if (b != ui::B_NONE) store::save(cfg);
}

// 初期化の画面の操作。確認の後に消去
static void pressReset(ui::View& view) {
  const ui::ResetPress press = ui::hitReset(tapX, tapY, portrait(), view.confirming);
  if (press == ui::RESET_START) view.confirming = true;
  if (press == ui::RESET_CANCEL) view.confirming = false;
  if (press != ui::RESET_ERASE) return;
  if (store::eraseAll()) restartErased();
  view.confirming = false;
  notify("初期化できませんでした", "もう一度お試しください");
}

// 設定画面のタブの操作。タブが押されたらtrue
static bool pressSettingsTab(ui::View& view) {
  const bool settings = view.page == ui::SETTINGS || view.page == ui::INFO || view.page == ui::RESET ||
                        view.page == ui::CERTIFICATION;
  if (!settings) return false;
  const int tab = ui::hitTab(ui::settingsTabs(portrait()), tapX, tapY);
  if (tab < 0) return false;
  view.open(ui::SETTINGS_PAGES[tab]);
  return true;
}

void loop() {
  static ui::View view;
  static bool lightOff = false;  // 操作による消灯
  static uint32_t lastOp = 0;
  static bool wasRec = false;
  static State s;
  static uint32_t copied = 0, copiedTv = 0, copiedRelease = 0;
  static ota::Updater updater(server, showUpdating, showResult);
  static WebUi web(server, cfg);
  static bool screenOff = false;
  bool fresh = false;
  if (!web.onPage) {
    web.onPage = [](int page) { view.open(page); lastOp = millis(); lightOff = false; };
    web.onKey = [](ui::Key k) {
      if (view.page == ui::UPDATE && k == ui::KEY_OK) pressUpdate();
      else view.key(k, s, portrait());
      lastOp = millis(); lightOff = false; };
    web.onTv = [](const tvtest::Command& c) { sendTv(c); };
    web.tv = []() -> const TvState& { return s.tv; };
    web.onLight = [](int d) {
      constexpr int STEP = 30;
      lastOp = millis();
      if (!d) {
        lightOff = !screenOff;
        return;
      }
      if (d < 0) d = -STEP; else d = STEP;
      lightOff = false;
      cfg.brightness = std::min(std::max(cfg.brightness + d, MIN_BRIGHTNESS), MAX_BRIGHTNESS);
      store::save(cfg);
    };
    web.history = []() -> const std::deque<Notice>& { return notifier.history(); };
    web.onDisplayChange = [](const Settings& n) {
      const bool rotated = n.rot != cfg.rot;
      cfg.rot = n.rot;
      cfg.scroll = n.scroll;
      cfg.brightness = n.brightness;
      cfg.notice = n.notice;
      cfg.updateCheck = n.updateCheck;
      cfg.updateUrl = n.updateUrl;
      cfg.night = n.night;
      cfg.nightOff = n.nightOff;
      cfg.idle = n.idle;
      cfg.nightStart = n.nightStart;
      cfg.nightEnd = n.nightEnd;
      if (rotated) applyRotation();
      lastOp = millis();
      notify("設定を反映しました", "ブラウザからの変更");
    };
    web.onRestart = [] { restartSaved({}, [] { server.handleClient(); }); };
  }
  if (serveInstall()) return;
  serveWeb(updater, web);
  if (updater.busy()) { delay(LOOP_MS); return; }
  if (downloader.installing()) return;
  checkRelease(view.page == ui::UPDATE);
  checkCard();
  const bool resumed = updating.exchange(false);  // 書き込みの失敗から復帰
  const uint32_t ms = millis();

  xSemaphoreTake(lock_, portMAX_DELAY);
  if (copied != sharedVersion) { s = shared; copied = sharedVersion; fresh = true; }
  if (fresh || copiedTv != tvVersion) { s.tv = sharedTv; copiedTv = tvVersion; }
  xSemaphoreGive(lock_);
  if (fresh || copiedRelease != downloader.version()) {
    copiedRelease = downloader.version();
    s.release = downloader.release();
  }

  static Connecting connecting;
  if (fresh) connecting.receive(s);
  if (connecting.apply(s, timeOk(), ms)) fresh = true;
  s.card = cardState;
  s.cardBytes = cardBytes;

  view.rows = ui::pageLayout(view.page, portrait()).rows;
  ui::View* touched = &view;
  if (screenOff) touched = nullptr;
  Action a = readTouch(ms, touched, &s);
  if (dragging) lastOp = ms;
  else if (view.glide.active() && !view.drag(view.glide.advance(ms), s, listRowH(view))) view.glide = ui::Glide();
  const bool touchUsed = a != NONE;
  if (!touchUsed) a = readButton(ms);
  // タッチが使えないときの予備: BOOTの長押しで設定モード
  if (watchSetupHold(ms)) { lastOp = millis(); return; }
  if (a != NONE) lastOp = ms;
  if (a != NONE && screenOff) {         // 消灯中は、画面の点灯のみ
    if (a == HOLD && lightOff) {        // 長押しで消した後の長押しは、一番暗い段から
      cfg.brightness = LIGHT_STEPS[0];
      store::save(cfg);
    }
    lightOff = false;
    a = NONE;
  }
  if (cfg.notice && fresh) notifier.update(s, time(nullptr), timeOk());
  const Notice* note = notifier.current(ms);
  if (note && note->keep) lightOff = false;
  if (a == TAP && note) {               // お知らせはタップで終了
    notifier.dismiss();
    note = nullptr;
    a = NONE;
  }
  switch (a) {
    case HOLD:                           // 1段ずつ明るく変更。最大の次は、タッチなら消灯、ボタンなら一番暗い段
      if (touchUsed && cfg.brightness >= *std::rbegin(LIGHT_STEPS)) { lightOff = true; break; }
      raiseBrightness();
      store::save(cfg);
      break;
    case LEFT:  view.turn(+1); break;
    case RIGHT: view.turn(-1); break;
    case UP:    view.swipe(+1, s, fromEdge(a)); break;
    case DOWN:  view.swipe(-1, s, fromEdge(a)); break;
    case TAP:
      if (pressSettingsTab(view)) break;
      if (view.page == ui::RESET) pressReset(view);
      else if (view.page == ui::INFO) {
        const int row = ui::hitRow(view, ui::infoLayout(portrait()), tapY, ui::INFO_COUNT);
        if (row == ui::INFO_CERTIFICATION && !s.device.certificationNumber.empty()) view.open(ui::CERTIFICATION);
      }
      else if (view.page == ui::SETTINGS) pressSetting(ui::hitSettings(tapX, tapY, portrait()), view);
      else if (view.page == ui::TVTEST) {
        const int c = ui::hitTv(tapX, tapY, portrait());
        if (c == ui::TV_LIST) view.open(ui::ONAIR);
        else if (c != ui::TV_NONE) sendTv({c, 0});
      } else if (view.page == ui::ONAIR) {
        const std::vector<Program>& programs = s.onAir[view.shownBand(s)];
        const int band = ui::hitTab(ui::bandTabs(s, portrait()), tapX, tapY);
        const int row = ui::hitList(view, tapY, programs.size(), portrait());
        if (band >= 0) view.selectBand(band);
        else if (s.tv.enabled && row >= 0) {  // 番組を押すとTVTestで選局
          sendTv({tvtest::TUNE, programs[row].channelId});
          view.open(ui::TVTEST);
        }
      } else if (view.page == ui::MENU) view.open(ui::hitMenu(tapX, tapY, lcd.width(), lcd.height()));
      else if (view.page == ui::WEB && ui::wifiButton(portrait()).has(tapX, tapY)) closeWebGuide(WiFi.localIP().toString().c_str(), s.wifi);
      else if (view.page == ui::UPDATE && ui::releaseLayout(portrait()).button.has(tapX, tapY)) pressUpdate();
      else if (view.page == ui::FRONT && s.recs.size() + s.watches.size() > 1) view.step(+1, s);
      break;
    default: break;
  }
  if (downloader.installing()) return;  // アップデート画面から元の画面への一瞬の切り替わりの防止
  constexpr uint32_t RETURN_MS = 30000, WEB_RETURN_MS = 180000;
  uint32_t returnMs = RETURN_MS;
  if (view.page == ui::WEB || view.page == ui::UPDATE || view.page == ui::TVTEST || view.page == ui::INFO ||
      view.page == ui::CERTIFICATION) returnMs = WEB_RETURN_MS;
  const bool keepClock = cfg.idle == IDLE_FRONT && view.page == ui::CLOCK;
  const int idlePage = ui::idlePage(cfg.idle, ms);
  if (!keepClock && view.page != idlePage && ms - lastOp > returnMs) {
    view = ui::View();
    view.open(idlePage);
  }
  const std::string& code = web.code();
  if (!code.empty()) lightOff = false;
  uint32_t idleMs = ms - lastOp;
  if ((note && (note->alert || note->keep)) || !code.empty()) idleMs = 0;  // 重要なお知らせは夜間も表示
  screenOff = updateBrightness(lightOff, idleMs, resumed, view.page == ui::WEB);
  const bool showTv = view.page == ui::TVTEST || web.watchingTv();
  if (showTv && !wantTv.exchange(true)) sendTv({tvtest::REFRESH, 0});
  if (!showTv) wantTv = false;
  const bool onAir = view.page == ui::ONAIR;
  if (onAir && !wantOnAir.exchange(true)) xTaskNotifyGive(netHandle);
  if (!onAir) wantOnAir = false;

  // 全部の録画が終わったら BYE (接続エラーで消えた場合は対象外)
  if (s.epgOk) {
    if (wasRec && s.recs.empty()) {
      constexpr uint32_t BYE_MS = 1200, DARK_MS = 400;
      show("BYE", BYE_MS);
      ui::message(canvas, "   ");  // 文字だけ消してから元の画面へ
      present();
      delay(DARK_MS);
    }
    wasRec = !s.recs.empty();
  }

  static bool wasOff = false;
  if (wasOff && !screenOff) seg14::glow.restart();
  wasOff = screenOff;
  constexpr uint32_t FAST_MS = 3000;  // 操作のあと、高速のままにする時間
  const bool active = !screenOff && (dragging || view.glide.active() || ui::clockRoll.active() || (view.page == ui::FRONT && ui::frontIntro.active()) || !seg14::glow.settled());
  setFast(active || downloader.busy() || ms - lastOp < FAST_MS);
  static uint32_t drawnOp = 0;
  const bool changed = active || fresh || resumed || lastOp != drawnOp;
  const bool showDevice = view.page == ui::INFO || view.page == ui::CERTIFICATION;
  if (showDevice && (fresh || s.device.version.empty())) s.device = describeDevice();
  if (!screenOff && needsDraw(ms, changed)) {
    if (lastOp != drawnOp) ui::scrolls.restart();
    drawnOp = lastOp;
    ui::moving = false;
    seg14::glow.begin(ms);
    std::string address = "オフライン";
    if (s.wifi) address = WiFi.localIP().toString().c_str();
    ui::draw(canvas, view, s, time(nullptr), timeOk(), ms, address, cfg);
    if (note) ui::notice(canvas, *note, ms);
    if (!code.empty()) ui::code(canvas, code);
    present();
  }
  if (dragging || view.glide.active()) { delay(1); return; }  // 一覧を送っている間は描画を優先
  delay(LOOP_MS);
}
