#pragma once
// 設定モード: 本体がWi-Fiの親機になり、スマホのブラウザから設定を受付
// 家の親機への接続は不要
#include <Arduino.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include "../model/settings.h"
#include "../model/stamp.h"

namespace store {
constexpr const char* AREA = "frontdisp";

inline std::string str(Preferences& p, const char* k, const char* d = "") {
  if (!p.isKey(k)) return d;
  return p.getString(k, d).c_str();
}
inline Settings load() {
  Settings s;
  Preferences p;
  if (!p.begin(AREA, true)) return s;  // 未設定
  s.ssid = str(p, "ssid"); s.pass = str(p, "pass");
  s.epg = str(p, "epg"); s.mirakurun = str(p, "mira");
  s.tvtest = str(p, "tvtest"); s.tvToken = str(p, "tvtoken");
  s.dhcp = p.getBool("dhcp", true);
  s.ip = str(p, "ip"); s.gateway = str(p, "gw");
  s.mask = str(p, "mask", "255.255.255.0"); s.dns = str(p, "dns");
  s.brightness = p.getInt("bright", DEFAULT_BRIGHTNESS);
  s.rot = p.getInt("rot", s.rot) & LAST_ROTATION;
  s.scroll = p.getInt("scroll", SCROLL_AUTO);
  if (s.scroll < SCROLL_AUTO || s.scroll >= SCROLL_COUNT) s.scroll = SCROLL_AUTO;
  s.notice = p.getBool("notice", true);
  s.ota = p.getBool("ota", true);
  s.updateCheck = p.getBool("upcheck", true);
  s.updateUrl = str(p, "upurl");
  s.night = p.getBool("night", false);
  s.nightOff = p.getBool("nightoff", false);
  s.idle = p.getInt("idle", IDLE_FRONT);
  s.nightStart = p.getInt("nstart", s.nightStart);
  s.nightEnd = p.getInt("nend", s.nightEnd);
  s.diskWarnGB = p.getInt("disk", DEFAULT_DISK_WARN_GB);
  p.end();
  return s;
}
inline bool save(const Settings& s) {
  Preferences p;
  if (!p.begin(AREA, false)) return false;
  p.putString("ssid", s.ssid.c_str()); p.putString("pass", s.pass.c_str());
  p.putString("epg", s.epg.c_str());   p.putString("mira", s.mirakurun.c_str());
  p.putString("tvtest", s.tvtest.c_str()); p.putString("tvtoken", s.tvToken.c_str());
  p.putBool("dhcp", s.dhcp);
  p.putString("ip", s.ip.c_str());     p.putString("gw", s.gateway.c_str());
  p.putString("mask", s.mask.c_str()); p.putString("dns", s.dns.c_str());
  p.putInt("bright", s.brightness);    p.putInt("rot", s.rot);
  p.putInt("scroll", s.scroll);
  p.putBool("notice", s.notice);       p.putBool("night", s.night);
  p.putBool("ota", s.ota);
  p.putBool("upcheck", s.updateCheck);
  p.putString("upurl", s.updateUrl.c_str());
  p.putBool("nightoff", s.nightOff);   p.putInt("idle", s.idle);
  p.putInt("nstart", s.nightStart);    p.putInt("nend", s.nightEnd);
  bool ok = p.putInt("disk", s.diskWarnGB) > 0;
  p.end();
  return ok;
}
// 本体で生成した鍵。なければ渡された値を保存して使用
inline std::string secret(const char* name, const std::string& fresh) {
  Preferences p;
  if (!p.begin(AREA, false)) return fresh;
  std::string key = str(p, name);
  if (key.empty()) { key = fresh; p.putString(name, key.c_str()); }
  p.end();
  return key;
}
// 再起動をまたいで残す文字列
inline std::string loadText(const char* name) {
  Preferences p;
  if (!p.begin(AREA, true)) return "";
  const std::string value = str(p, name);
  p.end();
  return value;
}
inline void saveText(const char* name, const std::string& value) {
  Preferences p;
  if (!p.begin(AREA, false)) return;
  if (value.empty()) p.remove(name); else p.putString(name, value.c_str());
  p.end();
}
// 次の起動だけ設定モード
inline void requestSetup() {
  Preferences p;
  if (p.begin(AREA, false)) { p.putBool("setup", true); p.end(); }
}
inline bool takeSetupRequest() {
  Preferences p;
  if (!p.begin(AREA, false)) return false;
  bool r = p.getBool("setup", false);
  if (r) p.putBool("setup", false);
  p.end();
  return r;
}
}  // namespace store

class Portal {
  static constexpr int HTTP_PORT = 80, DNS_PORT = 53;
  static constexpr uint32_t RESTART_MS = 3000;
  WebServer web_{HTTP_PORT};
  DNSServer dns_;
  Settings& s_;
  std::vector<setup_page::Network> nets_;
  uint32_t savedAt_ = 0;

  void send(const std::string& html, int code = HTTP_CODE_OK) {
    web_.sendHeader("Cache-Control", "no-store");
    web_.send(code, "text/html; charset=utf-8", html.c_str());
  }

 public:
  std::string ssid, pass;
  explicit Portal(Settings& s) : s_(s) {}

  void begin() {
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP_STA);
    constexpr size_t MAX_NETWORKS = 12;
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n; ++i) {
      std::string name = WiFi.SSID(i).c_str();
      bool dup = name.empty();
      for (auto& e : nets_) dup |= e.ssid == name;
      if (!dup && nets_.size() < MAX_NETWORKS) nets_.push_back({name, (int)WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN});
    }
    WiFi.scanDelete();
    WiFi.mode(WIFI_AP);

    constexpr size_t BUFFER = 24;
    constexpr int ID_SHIFT = 32, WIFI_CHANNEL = 1, MAX_PHONES = 2;
    constexpr unsigned ID_MASK = 0xFFFF, PASS_RANGE = 100000000;
    char b[BUFFER];
    snprintf(b, sizeof b, "FrontDisplay-%04X", (unsigned)(ESP.getEfuseMac() >> ID_SHIFT) & ID_MASK);
    ssid = b;
    snprintf(b, sizeof b, "%08u", (unsigned)(esp_random() % PASS_RANGE));  // 毎回変更
    pass = b;
    WiFi.softAP(ssid.c_str(), pass.c_str(), WIFI_CHANNEL, 0, MAX_PHONES);
    dns_.start(DNS_PORT, "*", WiFi.softAPIP());

    web_.on("/", HTTP_GET, [this] { send(setup_page::form(s_, nets_, "", !s_.pass.empty(), !s_.ssid.empty() && s_.pass.empty())); });
    web_.on("/save", HTTP_POST, [this] {
      Settings n = s_;
      std::string err = setup_page::apply(n, [this](const char* k) { return std::string(web_.arg(k).c_str()); });
      if (err.empty() && !store::save(n)) err = "保存できませんでした。もう一度お試しください";
      if (!err.empty()) {
        // 入力した内容を残してエラーを表示 (パスワードだけは再入力)
        auto v = [this](const char* k) { return std::string(web_.arg(k).c_str()); };
        n = s_;
        setup_page::applyRaw(n, v);
        send(setup_page::form(n, nets_, err, !s_.pass.empty(), v("open") == "1"));
        return;
      }
      s_ = n;
      send(setup_page::saved());
      savedAt_ = stamp(millis());
    });
    // それ以外のURLは設定ページへ (スマホの接続確認に反応させて自動で表示)
    web_.onNotFound([this] {
      web_.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/");
      web_.send(HTTP_CODE_FOUND, "text/plain", "");
    });
    web_.begin();
  }

  void loop() {
    dns_.processNextRequest();
    web_.handleClient();
  }
  bool phoneConnected() { return WiFi.softAPgetStationNum() > 0; }
  bool saved() const { return savedAt_ != 0; }
  bool finished() const { return savedAt_ && millis() - savedAt_ > RESTART_MS; }
};
