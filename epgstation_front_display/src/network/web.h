#pragma once
// 通常動作中のブラウザ画面。本体を操作するリモコンと、設定の変更。
// 初回は本体に出る確認番号を入力し、以後はCookieで確認
#include <Arduino.h>
#include <WebServer.h>
#include <functional>
#include "../model/stamp.h"
#include "ota.h"
#include "portal.h"
#include "../ui/ui.h"

class WebUi {
  static constexpr uint32_t CODE_MS = 180000;     // 確認番号の有効時間
  static constexpr uint32_t LOCK_MS = 300000;     // 間違いが続いたときの停止時間
  static constexpr uint32_t RESTART_MS = 1500;
  static constexpr int MAX_FAILURES = 5;
  static constexpr int COOKIE_SEC = 365 * 24 * 3600;  // ブラウザの登録の有効時間
  static constexpr uint32_t CODE_RANGE = 1000000;

  WebServer& web_;
  Settings& cfg_;
  std::string token_, code_;
  uint32_t codeAt_ = 0, lockedAt_ = 0, restartAt_ = 0;
  int failures_ = 0;
  uint32_t tvAt_ = 0;

  std::string arg(const char* k) { return web_.arg(k).c_str(); }
  void send(const std::string& body, int status = HTTP_CODE_OK) {
    web_.sendHeader("Cache-Control", "no-store");
    web_.sendHeader("X-Frame-Options", "DENY");
    web_.send(status, "text/html; charset=utf-8", setup_page::shell(body).c_str());
  }
  void redirect() {
    web_.sendHeader("Location", "/");
    web_.send(HTTP_CODE_SEE_OTHER, "text/plain", "");
  }

  bool allowed() {
    const std::string cookies = std::string("; ") + web_.header("Cookie").c_str() + ";";
    return cookies.find("; fd=" + token_ + ";") != std::string::npos;
  }
  bool locked() const { return lockedAt_ && millis() - lockedAt_ < LOCK_MS; }

  void login(const std::string& error) {
    std::string b = "<h1>本体の設定</h1>";
    if (!error.empty()) b += "<p class=\"e\" role=\"alert\">" + error + "</p>";
    if (code_.empty()) {
      b += "<p>このブラウザを登録します。ボタンを押すと、本体の画面に確認番号が出ます。</p>"
           "<form method=\"post\" action=\"/code\"><button class=\"go\">確認番号を表示</button></form>";
    } else {
      b += "<p>本体の画面に出ている6桁の番号を入力してください。</p><form method=\"post\" action=\"/login\">"
           "<label for=\"code\">確認番号</label><input id=\"code\" name=\"code\" inputmode=\"numeric\" maxlength=\"6\" "
           "autocomplete=\"off\" autofocus required><button class=\"go\">登録</button></form>";
    }
    send(b);
  }

  // リモコン。パソコンでは矢印、Enter、Escのキーにも対応
  void remote() {
    const auto key = [](const char* label, const char* name, int k) {
      return std::string("<button class=\"p\" aria-label=\"") + name + "\" data-k=\"" + std::to_string(k) + "\">" + label + "</button>";
    };
    std::string b = "<h1>リモコン</h1>";
    if (tv().enabled) b += tvPanel();
    b += "<h2>この本体</h2><div class=\"r\">";
    b += "<i></i>" + key("▲", "上", ui::KEY_UP) + "<i></i>";
    b += key("◀", "左", ui::KEY_LEFT) + key("決定", "決定", ui::KEY_OK) + key("▶", "右", ui::KEY_RIGHT);
    b += key("戻る", "戻る", ui::KEY_BACK) + key("▼", "下", ui::KEY_DOWN) + "<button class=\"p\" data-l=\"0\">消灯</button></div>";
    b += "<div class=\"g\"><button class=\"p\" data-l=\"-1\">暗く</button><button class=\"p\" data-l=\"1\">明るく</button></div>";
    b += "<h2>画面</h2><div class=\"g\">";
    for (int i = 0; i < ui::PAGE_COUNT; ++i)
      b += "<button class=\"p\" data-p=\"" + std::to_string(i) + "\">" + ui::PAGE_NAMES[i] + "</button>";
    b += "<button class=\"p\" data-p=\"" + std::to_string(ui::UPDATE) + "\">アップデート</button>";
    b += "</div><small id=\"m\" role=\"status\"></small>" + notices() + "<p><a class=\"b\" href=\"/settings\">本体の設定</a></p><small>バージョン " + ota::versionLabel() + "</small>";
    b += "<script>var DENIED=403,VIBRATE_MS=15,m=document.getElementById('m');function go(d){"
         "fetch('/go',{method:'POST',body:new URLSearchParams(d)}).then(function(r){"
         "if(r.status==DENIED)location.reload();m.textContent=''}).catch(function(){m.textContent='本体に接続できません'})}"
         "document.querySelectorAll('.p').forEach(function(b){b.onclick=function(){"
         "if(navigator.vibrate)navigator.vibrate(VIBRATE_MS);go(b.dataset)}});"
         "var K={ArrowLeft:0,ArrowRight:1,ArrowUp:2,ArrowDown:3,Enter:4,Escape:5};"
         "document.onkeydown=function(e){if(!(e.key in K))return;"
         "if(e.key=='Enter'&&/^(A|BUTTON)$/.test(e.target.tagName))return;e.preventDefault();go({k:K[e.key]})}</script>";
    send(b);
  }

  // TVTestの操作。局のボタンは一覧の取得後に追加
  static std::string tvPanel() {
    const auto button = [](const char* label, int command) {
      return "<button class=\"p\" data-c=\"" + std::to_string(command) + "\">" + label + "</button>";
    };
    std::string b = "<h2>TVTest</h2><p id=\"tn\" role=\"status\">接続中…</p><div class=\"g\">";
    b += button("◀ CH", tvtest::PREV) + button("CH ▶", tvtest::NEXT) + "</div><div class=\"g\">";
    b += button("音量 －", tvtest::VOLUME_DOWN) + button("音量 ＋", tvtest::VOLUME_UP) + button("消音", tvtest::MUTE);
    b += "</div><div class=\"g\">" + button("全画面", tvtest::FULLSCREEN) + button("字幕", tvtest::CAPTION) + "</div>";
    return b + "<details><summary>局を選ぶ</summary><div id=\"tc\"></div></details><script>"
      "var POLL_MS=2000,tn=document.getElementById('tn'),tc=document.getElementById('tc'),td='';"
      "function tl(){fetch('/tv/channels').then(function(r){return r.json()}).then(function(l){tc.textContent='';var g='',d;"
      "l.forEach(function(c){if(c.g!==g||!d){g=c.g;var h=document.createElement('small');h.textContent=g;tc.append(h);"
      "d=document.createElement('div');d.className='g';tc.append(d)}var b=document.createElement('button');b.className='p';"
      "b.textContent=c.n;b.onclick=function(){go({c:" + std::to_string(tvtest::TUNE) + ",id:c.i})};d.append(b)})}).catch(function(){td=''})}"
      "function tp(){if(document.hidden)return setTimeout(tp,POLL_MS);fetch('/tv').then(function(r){return r.json()}).then(function(s){"
      "var t='接続中…',v='音量 '+s.volume;if(s.mute)v='消音中';if(s.ok)t=(s.name||'未選局')+'　'+v;tn.textContent=s.error||t;"
      "if(s.channels&&s.driver!==td){td=s.driver;tl()}}).catch(function(){}).then(function(){setTimeout(tp,POLL_MS)})}tp()</script>";
  }

  void sendJson(const JsonDocument& d) {
    std::string body;
    serializeJson(d, body);
    web_.sendHeader("Cache-Control", "no-store");
    web_.send(HTTP_CODE_OK, "application/json", body.c_str());
  }
  void tvStatus() {
    tvAt_ = stamp(millis());
    const TvState& t = tv();
    JsonDocument d;
    d["ok"] = t.ok;
    d["error"] = t.error;
    d["name"] = t.name;
    d["driver"] = t.driver;
    d["volume"] = t.volume;
    d["mute"] = t.mute;
    d["channels"] = t.channels != nullptr;
    sendJson(d);
  }
  void tvChannels() {
    JsonDocument d;
    JsonArray list = d.to<JsonArray>();
    if (tv().channels) for (const TvChannel& c : *tv().channels) {
      JsonObject o = list.add<JsonObject>();
      o["i"] = std::to_string(c.channelId);
      o["n"] = c.name;
      o["g"] = c.group;
    }
    sendJson(d);
  }

  void settings(const Settings& s, const std::string& error, const std::string& message, bool open) {
    std::string top = "<p><a class=\"b\" href=\"/\">リモコンに戻る</a></p><small>バージョン " + ota::versionLabel() + "</small>";
    if (!message.empty()) top += "<p class=\"k\" role=\"status\">" + message + "</p>";
    web_.sendHeader("Cache-Control", "no-store");
    web_.sendHeader("X-Frame-Options", "DENY");
    web_.send(HTTP_CODE_OK, "text/html; charset=utf-8",
              setup_page::form(s, {}, error, !cfg_.pass.empty(), open, true, top).c_str());
  }

  std::string notices() const {
    std::string b = "<h2>お知らせの履歴</h2>";
    if (history().empty()) return b + "<small>まだありません</small>";
    b += "<ul>";
    for (const Notice& n : history()) {
      b += "<li>";
      if (n.at) b += ui::hhmm(n.at) + " ";
      b += setup_page::html(n.title);
      if (!n.body.empty()) b += "<small>" + setup_page::html(n.body) + "</small>";
      b += "</li>";
    }
    return b + "</ul>";
  }

  void requestCode() {
    if (!locked()) {
      constexpr size_t BUFFER = 8;
      char b[BUFFER];
      snprintf(b, sizeof b, "%06u", (unsigned)(esp_random() % CODE_RANGE));
      code_ = b;
      codeAt_ = millis();
    }
    redirect();
  }

  void checkCode() {
    if (code_.empty() || !ota::same(arg("code"), code_)) {
      if (++failures_ >= MAX_FAILURES) { lockedAt_ = stamp(millis()); failures_ = 0; code_.clear(); }
      if (locked()) login("間違いが続いたため、5分間登録を止めています"); else login("番号が違います");
      return;
    }
    code_.clear();
    failures_ = 0;
    const std::string cookie = "fd=" + token_ + "; Max-Age=" + std::to_string(COOKIE_SEC) + "; Path=/; HttpOnly; SameSite=Strict";
    web_.sendHeader("Set-Cookie", cookie.c_str());
    redirect();
  }

  void save() {
    Settings n = cfg_;
    const auto get = [this](const char* k) { return arg(k); };
    std::string error = setup_page::apply(n, get);
    if (error.empty() && !store::save(n)) error = "保存できませんでした。もう一度お試しください";
    if (!error.empty()) {
      setup_page::applyRaw(n, get);
      settings(n, error, "", arg("open") == "1");
      return;
    }
    if (setup_page::needsRestart(cfg_, n)) {
      send("<h1>保存しました</h1><p>本体が再起動します。20秒ほど待ってから開き直してください。</p>"
           "<p><a href=\"/\">リモコンを開く</a></p>");
      restartAt_ = stamp(millis());
      return;
    }
    onDisplayChange(n);
    settings(cfg_, "", "保存しました", cfg_.pass.empty());
  }

  void go() {
    if (web_.hasArg("p")) {
      const int i = atoi(arg("p").c_str());
      if (i == ui::UPDATE) onPage(i);
      else if (i >= 0 && i < ui::PAGE_COUNT) onPage(ui::PAGE_ORDER[i]);
    } else if (web_.hasArg("k")) {
      const int k = atoi(arg("k").c_str());
      if (k >= 0 && k < ui::KEY_COUNT) onKey((ui::Key)k);
    } else if (web_.hasArg("c")) {
      const int c = atoi(arg("c").c_str());
      if (c >= 0 && c < tvtest::TYPE_COUNT) onTv({c, atoll(arg("id").c_str())});
    } else if (web_.hasArg("l")) {
      onLight(atoi(arg("l").c_str()));
    }
    web_.send(HTTP_CODE_NO_CONTENT, "text/plain", "");
  }

 public:
  std::function<void(int)> onPage;
  std::function<void(ui::Key)> onKey;
  std::function<void(const tvtest::Command&)> onTv;
  std::function<const TvState&()> tv;
  std::function<void(int)> onLight;  // 正: 明るく 負: 暗く 0: 消灯と点灯の切り替え
  std::function<const std::deque<Notice>&()> history;
  std::function<void(const Settings&)> onDisplayChange;

  WebUi(WebServer& web, Settings& cfg) : web_(web), cfg_(cfg) {}

  void start() {
    token_ = store::secret("webkey", ota::randomHex());
    web_.on("/", HTTP_GET, [this] {
      if (allowed()) remote(); else login("");
    });
    web_.on("/settings", HTTP_GET, [this] {
      if (allowed()) settings(cfg_, "", "", cfg_.pass.empty()); else redirect();
    });
    web_.on("/tv", HTTP_GET, [this] { if (allowed()) tvStatus(); else web_.send(HTTP_CODE_FORBIDDEN, "text/plain", ""); });
    web_.on("/tv/channels", HTTP_GET, [this] { if (allowed()) tvChannels(); else web_.send(HTTP_CODE_FORBIDDEN, "text/plain", ""); });
    web_.on("/code", HTTP_POST, [this] { requestCode(); });
    web_.on("/login", HTTP_POST, [this] { checkCode(); });
    web_.on("/save", HTTP_GET, [this] { redirect(); });
    web_.on("/save", HTTP_POST, [this] { if (allowed()) save(); else redirect(); });
    web_.on("/go", HTTP_POST, [this] { if (allowed()) go(); else web_.send(HTTP_CODE_FORBIDDEN, "text/plain", ""); });
  }

  void loop() {
    if (!code_.empty() && millis() - codeAt_ > CODE_MS) code_.clear();
    if (restartAt_ && millis() - restartAt_ > RESTART_MS) {
      ota::confirm();
      ESP.restart();
    }
  }

  // ブラウザでTVTestの状態を見ているか
  bool watchingTv() const {
    constexpr uint32_t KEEP_MS = 6000;
    return tvAt_ && millis() - tvAt_ < KEEP_MS;
  }
  // 本体に出す確認番号。なければ空
  const std::string& code() const { return code_; }
};
