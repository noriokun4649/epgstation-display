#pragma once
// 本体に保存する設定と、その入力チェック・設定ページのHTML (通信と保存には依存なし)
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>
#include "version.h"

// 番組名の送り方。自動は、横画面で横、縦画面で縦
enum Scroll { SCROLL_AUTO, SCROLL_HORIZONTAL, SCROLL_VERTICAL, SCROLL_COUNT };

// 操作していないときの画面
enum Idle { IDLE_FRONT, IDLE_CLOCK, IDLE_ROTATE, IDLE_COUNT };

constexpr int LAST_ROTATION = 3;                          // 回転値の最大。範囲を絞るマスクも兼用
constexpr int MIN_BRIGHTNESS = 10, MAX_BRIGHTNESS = 255;
constexpr int DEFAULT_BRIGHTNESS = 180, DEFAULT_DISK_WARN_GB = 100;
constexpr int DEFAULT_NIGHT_START = 23, DEFAULT_NIGHT_END = 6;
constexpr int LAST_HOUR = 23, MAX_DISK_WARN_GB = 100000;
constexpr size_t MAX_SSID = 32, MIN_PASS = 8, MAX_PASS = 64, MAX_TOKEN = 64, MAX_URL = 200;
constexpr int STRONG_RSSI = -60, NORMAL_RSSI = -75;         // 電波の強さの境界 (dBm)
constexpr int EPG_PORT = 8888, MIRAKURUN_PORT = 40772, TVTEST_PORT = 8765;

struct Settings {
  std::string ssid, pass;
  std::string epg;                 // "http://192.168.1.10:8888"
  std::string mirakurun;           // 空ならチューナー表示なし
  std::string tvtest, tvToken;     // TVTest-WebAPIの接続先とトークン。空なら操作なし
  bool dhcp = true;
  std::string ip, gateway, mask = "255.255.255.0", dns;
  int brightness = DEFAULT_BRIGHTNESS;  // MIN_BRIGHTNESS〜MAX_BRIGHTNESS
  int rot = 1;                     // 0=縦 1=横 2=縦(逆さ) 3=横(逆さ)
  int scroll = SCROLL_AUTO;        // Scrollの値
  int diskWarnGB = DEFAULT_DISK_WARN_GB;
  bool notice = true;              // お知らせの表示
  bool ota = true;                 // Wi-Fi経由の書き込みの許可
  bool updateCheck = true;         // 新しい版の自動の確認
  std::string updateUrl;           // 更新情報のURL。空なら既定のURL
  std::string updateSource() const {
    if (updateUrl.empty()) return DEFAULT_UPDATE_URL;
    return updateUrl;
  }
  bool night = false;              // 夜間の自動減光
  bool nightOff = false;           // 夜間は暗くする代わりに消灯
  int idle = IDLE_FRONT;           // Idleの値
  int nightStart = DEFAULT_NIGHT_START, nightEnd = DEFAULT_NIGHT_END;  // 時 (0-23)。同じ値なら減光なし
  bool inNight(int hour) const {
    if (!night || nightStart == nightEnd) return false;
    if (nightStart < nightEnd) return hour >= nightStart && hour < nightEnd;
    return hour >= nightStart || hour < nightEnd;
  }
  bool ready() const { return !ssid.empty() && !epg.empty(); }
};

namespace setup_page {
inline std::string trim(const std::string& s) {
  size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  if (a == std::string::npos) return "";
  return s.substr(a, b - a + 1);
}

inline bool validIp(const std::string& s) {
  constexpr int LAST_PART = 3, MAX_DIGITS = 3, MAX_VALUE = 255, RADIX = 10;
  int part = 0, digits = 0, value = 0;
  for (char c : s) {
    if (c == '.') { if (!digits || ++part > LAST_PART) return false; digits = value = 0; }
    else if (c >= '0' && c <= '9') { value = value * RADIX + c - '0'; if (++digits > MAX_DIGITS || value > MAX_VALUE) return false; }
    else return false;
  }
  return part == LAST_PART && digits > 0;
}

// "192.168.1.10" だけでも "http://192.168.1.10:8888" に補完。不正なら false
inline bool normalizeUrl(const std::string& in, int defaultPort, std::string& out) {
  static const std::string SCHEME = "http://";
  constexpr size_t MAX_PORT_DIGITS = 5;
  constexpr int MAX_PORT = 65535;
  std::string s = trim(in);
  if (s.rfind("https://", 0) == 0) return false;
  if (s.rfind(SCHEME, 0) == 0) s = s.substr(SCHEME.size());
  while (!s.empty() && s.back() == '/') s.pop_back();
  if (s.empty()) return false;
  for (unsigned char c : s) if (c <= ' ' || c > '~' || c == '"' || c == '<' || c == '>' || c == '@' || c == '?' || c == '#') return false;
  size_t slash = s.find('/');
  std::string host = s.substr(0, slash), path;
  if (slash != std::string::npos) path = s.substr(slash);
  size_t colon = host.find(':');
  if (colon == 0) return false;
  if (colon == std::string::npos) {
    if (path.empty()) host += ":" + std::to_string(defaultPort);
  } else {
    std::string port = host.substr(colon + 1);
    if (port.empty() || port.size() > MAX_PORT_DIGITS) return false;
    for (char c : port) if (c < '0' || c > '9') return false;
    int n = atoi(port.c_str());
    if (n < 1 || n > MAX_PORT) return false;
  }
  std::string name = host.substr(0, host.find(':'));
  // 数字とドットだけならIPアドレスとして確認
  if (name.find_first_not_of("0123456789.") == std::string::npos && !validIp(name)) return false;
  out = SCHEME + host + path;
  return true;
}

// 更新情報のURL。httpsとhttpに対応
inline bool validUpdateUrl(const std::string& s) {
  if (s.size() > MAX_URL) return false;
  size_t host = std::string::npos;
  for (const std::string scheme : {"https://", "http://"}) if (s.rfind(scheme, 0) == 0) host = scheme.size();
  if (host == std::string::npos || s.find('/', host) == std::string::npos || s[host] == '/') return false;
  return std::all_of(s.begin(), s.end(), [](char c) { return c > ' ' && c <= '~' && c != '"' && c != '<' && c != '>'; });
}

inline std::string html(const std::string& s) {
  std::string o;
  for (char c : s) switch (c) {
    case '&': o += "&amp;"; break;  case '<': o += "&lt;"; break;
    case '>': o += "&gt;"; break;   case '"': o += "&quot;"; break;
    case '\'': o += "&#39;"; break; default: o += c;
  }
  return o;
}

inline int hourOf(const std::string& s) {
  return std::min(std::max(atoi(s.c_str()), 0), LAST_HOUR);
}

// 入力エラーにならない項目の反映
template <class Get> void applyOptions(Settings& s, Get get) {
  s.notice = get("notice") == "1";
  s.ota = get("ota") == "1";
  s.updateCheck = get("upcheck") == "1";
  s.night = get("night") == "1";
  s.nightStart = hourOf(get("nstart"));
  s.nightEnd = hourOf(get("nend"));
  // 送られてこない項目は今の値のまま
  const std::string idle = get("idle"), nightOff = get("nightoff");
  if (!idle.empty()) s.idle = std::min(std::max(atoi(idle.c_str()), 0), IDLE_COUNT - 1);
  if (!nightOff.empty()) s.nightOff = nightOff == "1";
  const std::string bright = get("bright"), rot = get("rot"), scroll = get("scroll");
  if (!bright.empty()) s.brightness = std::min(std::max(atoi(bright.c_str()), MIN_BRIGHTNESS), MAX_BRIGHTNESS);
  if (!rot.empty()) s.rot = std::min(std::max(atoi(rot.c_str()), 0), LAST_ROTATION);
  if (!scroll.empty()) s.scroll = std::min(std::max(atoi(scroll.c_str()), 0), SCROLL_COUNT - 1);
}

// エラー時に入力内容を残すための反映。検査なし (パスワードだけは再入力)
template <class Get> void applyRaw(Settings& n, Get get) {
  n.ssid = get("ssid"); n.epg = get("epg"); n.mirakurun = get("mira"); n.tvtest = get("tvt");
  n.updateUrl = get("upurl");
  n.dhcp = get("ipmode") != "static";
  n.ip = get("ip"); n.gateway = get("gw"); n.mask = get("mask"); n.dns = get("dns");
  applyOptions(n, get);
  n.diskWarnGB = atoi(get("disk").c_str());
}

// 通信に関わる項目が変わったか
inline bool needsRestart(const Settings& a, const Settings& b) {
  return a.ssid != b.ssid || a.pass != b.pass || a.epg != b.epg || a.mirakurun != b.mirakurun || a.tvtest != b.tvtest || a.tvToken != b.tvToken || a.dhcp != b.dhcp ||
         a.ip != b.ip || a.gateway != b.gateway || a.mask != b.mask || a.dns != b.dns ||
         a.diskWarnGB != b.diskWarnGB || a.ota != b.ota;
}

// 送信された値 (取り出しは get(名前)) の検査と s への反映。戻り値はエラー文 (空なら成功)
template <class Get> std::string apply(Settings& s, Get get) {
  Settings n = s;
  n.ssid = get("ssid");
  if (n.ssid.empty() || n.ssid.size() > MAX_SSID) return "Wi-Fiの名前を入力してください";
  std::string pass = get("pass");
  if (get("open") == "1") n.pass = "";
  else if (!pass.empty()) {
    if (pass.size() < MIN_PASS || pass.size() > MAX_PASS) return "Wi-Fiのパスワードは8文字以上です";
    n.pass = pass;
  } else if (n.ssid != s.ssid) return "Wi-Fiのパスワードを入力してください";

  if (!normalizeUrl(get("epg"), EPG_PORT, n.epg)) return "EPGStationのアドレスが正しくありません (httpsは使えません)";
  if (trim(get("mira")).empty()) n.mirakurun = "";
  else if (!normalizeUrl(get("mira"), MIRAKURUN_PORT, n.mirakurun)) return "Mirakurunのアドレスが正しくありません";

  if (trim(get("tvt")).empty()) { n.tvtest = ""; n.tvToken = ""; }
  else if (!normalizeUrl(get("tvt"), TVTEST_PORT, n.tvtest)) return "TVTestのアドレスが正しくありません";
  const std::string token = trim(get("tvtoken"));
  if (!n.tvtest.empty() && !token.empty()) {
    const bool valid = std::all_of(token.begin(), token.end(), [](char c) { return c > ' ' && c <= '~'; });
    if (!valid || token.size() > MAX_TOKEN) return "TVTestのトークンが正しくありません";
    n.tvToken = token;
  }
  if (!n.tvtest.empty() && n.tvToken.empty()) return "TVTestのトークンを入力してください";

  n.updateUrl = trim(get("upurl"));
  if (!n.updateUrl.empty() && !validUpdateUrl(n.updateUrl)) return "アップデートのURLが正しくありません";

  n.dhcp = get("ipmode") != "static";
  if (!n.dhcp) {
    n.ip = trim(get("ip")); n.gateway = trim(get("gw")); n.mask = trim(get("mask")); n.dns = trim(get("dns"));
    if (n.dns.empty()) n.dns = n.gateway;
    if (!validIp(n.ip) || !validIp(n.gateway) || !validIp(n.mask) || !validIp(n.dns))
      return "固定IPの項目を確認してください";
  }
  applyOptions(n, get);
  n.diskWarnGB = std::min(std::max(atoi(get("disk").c_str()), 0), MAX_DISK_WARN_GB);
  s = n;
  return "";
}

inline std::string shell(const std::string& body) {
  return R"(<!DOCTYPE html><html lang="ja"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>本体の設定</title><style>
body{margin:0;background:#0b1514;color:#e4f5f0;font:16px/1.6 system-ui,sans-serif}main{max-width:480px;margin:auto;padding:20px 18px 48px}
h1{font-size:22px;margin:0 0 12px}h2{font-size:17px;color:#52ffd8;margin:32px 0 4px}label{display:block;margin:14px 0 4px}
input:not([type=checkbox]):not([type=radio]){box-sizing:border-box;width:100%;padding:12px;font-size:16px;color:#fff;background:#152624;border:1px solid #55807a;border-radius:8px}
small{color:#a3c4bd;display:block}.c{display:flex;align-items:center;gap:10px;min-height:44px;margin:4px 0}.c input{width:22px;height:22px;accent-color:#52ffd8}
.n{display:flex;justify-content:space-between;width:100%;min-height:46px;padding:10px 12px;margin:6px 0;background:#152624;color:#fff;border:1px solid #2f4d48;border-radius:8px;font-size:16px;text-align:left}
.go{width:100%;min-height:52px;margin-top:32px;border:0;border-radius:8px;background:#52ffd8;color:#04211b;font-size:18px;font-weight:700}
.g{display:flex;flex-wrap:wrap;gap:8px;margin:8px 0}.p{flex:1 1 22%;min-height:48px;background:#152624;color:#fff;border:1px solid #55807a;border-radius:8px;font-size:15px}.p:active{background:#2f4d48}
ul{padding-left:20px}
.r{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;max-width:340px;margin:16px auto}.r .p{min-height:76px;font-size:20px}.p{touch-action:manipulation;cursor:pointer}.b{display:block;text-align:center;padding:13px;border:1px solid #55807a;border-radius:8px;text-decoration:none}
summary{padding:12px 0;cursor:pointer}#tn{font-size:18px;margin:4px 0}
.k{background:#12403a;border-radius:8px;padding:12px;margin:12px 0}select{box-sizing:border-box;width:100%;padding:12px;font-size:16px;color:#fff;background:#152624;border:1px solid #55807a;border-radius:8px}input[type=range]{padding:12px 0!important;accent-color:#52ffd8}a{color:#52ffd8}
.s{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin:20px 0 10px}.s b{padding:10px 12px;font:600 13px/1.4 ui-monospace,monospace;background:#152624;color:#a3c4bd;clip-path:polygon(10px 0,100% 0,100% calc(100% - 10px),calc(100% - 10px) 100%,0 100%,0 10px);animation:on .3s forwards}
.s b:nth-child(2){animation-delay:1.8s}.s b:nth-child(3){animation-delay:2.5s}@keyframes on{to{background:#52ffd8;color:#04211b}}
.m{height:12px;margin:0 0 20px;background:repeating-linear-gradient(90deg,#52ffd8 0 6px,transparent 6px 9px);animation:grow 20s linear both}@keyframes grow{from{width:0}to{width:100%}}
.e{background:#4a1a16;border-radius:8px;padding:12px;margin:12px 0}#st{display:none}
</style><main>)" + body + "</main></html>";
}

struct Network { std::string ssid; int rssi; bool open; };

// 条件を満たすときだけ付ける文字列
inline std::string textIf(bool condition, const std::string& text) {
  if (condition) return text;
  return "";
}
inline const char* signalText(int rssi) {
  if (rssi > STRONG_RSSI) return "強い";
  if (rssi > NORMAL_RSSI) return "普通";
  return "弱い";
}

// 入力欄の範囲と文字数の属性
inline std::string range(int from, int to) {
  return "min=\"" + std::to_string(from) + "\" max=\"" + std::to_string(to) + "\"";
}
inline std::string maxLength(size_t size) { return " maxlength=\"" + std::to_string(size) + "\""; }

inline std::string form(const Settings& s, const std::vector<Network>& nets, const std::string& error,
                        bool hasPass, bool open, bool running = false, const std::string& top = "") {
  auto field = [](const char* label, const char* name, const std::string& v, const std::string& extra, const char* note) {
    return std::string("<label for=\"") + name + "\">" + label + "</label><input id=\"" + name + "\" name=\"" + name +
           "\" value=\"" + html(v) + "\" autocapitalize=\"none\" autocorrect=\"off\" spellcheck=\"false\" " + extra + ">" +
           textIf(*note, std::string("<small>") + note + "</small>");
  };
  auto check = [](const char* label, const char* name, bool on) {
    std::string t = std::string("<label class=\"c\"><input type=\"checkbox\" value=\"1\" name=\"") + name + "\"";
    if (on) t += " checked";
    return t + ">" + label + "</label>";
  };
  const std::string hourInput = "type=\"number\" " + range(0, LAST_HOUR);
  auto select = [](const char* label, const char* name, int value, const std::vector<const char*>& names) {
    std::string t = std::string("<label for=\"") + name + "\">" + label + "</label><select id=\"" + name + "\" name=\"" + name + "\">";
    for (int i = 0; i < (int)names.size(); ++i) {
      t += "<option value=\"" + std::to_string(i) + "\"";
      if (i == value) t += " selected";
      t += std::string(">") + names[i] + "</option>";
    }
    return t + "</select>";
  };
  std::string display = "<h2>表示</h2>" + field("明るさ", "bright", std::to_string(s.brightness), "type=\"range\" " + range(MIN_BRIGHTNESS, MAX_BRIGHTNESS), "");
  display += select("画面の向き", "rot", s.rot, {"縦", "横", "縦 (逆さ)", "横 (逆さ)"});
  display += select("番組名のスクロール", "scroll", s.scroll, {"自動", "横", "縦"});
  display += check("録画の開始や完了を画面で知らせる", "notice", s.notice);
  display += select("待機中の画面", "idle", s.idle, {"前面", "時計", "順番に切り替え"});
  display += check("夜は画面を暗くするか消す", "night", s.night);
  display += select("夜の動作", "nightoff", s.nightOff, {"暗くする", "消す (重要なお知らせのときだけ点灯)"});
  display += field("始める時刻 (時)", "nstart", std::to_string(s.nightStart), hourInput, "");
  display += field("終える時刻 (時)", "nend", std::to_string(s.nightEnd), hourInput, "夜でも、触ると30秒だけ明るくなります");
  std::string b = "<h1>本体の設定</h1>";
  if (!error.empty()) b += "<p class=\"e\" role=\"alert\">" + html(error) + "</p>";
  b += top + "<form method=\"post\" action=\"/save\">";
  if (running) b += display;
  b += "<h2>Wi-Fi</h2>";
  if (nets.empty() && !running) b += "<small>見つかりませんでした。名前を入力してください。</small>";
  for (auto& n : nets)
    b += "<button type=\"button\" class=\"n\" data-s=\"" + html(n.ssid) + "\" data-o=\"" + std::to_string(n.open) + "\"><span>" +
         html(n.ssid) + "</span><span>" + signalText(n.rssi) + "</span></button>";
  b += field("名前 (SSID)", "ssid", s.ssid, "required" + maxLength(MAX_SSID), "2.4GHzのみ使えます");
  b += field("パスワード", "pass", "", "type=\"password\" autocomplete=\"off\"" + maxLength(MAX_PASS),
             textIf(hasPass, "Wi-Fiを変えない場合は空欄 (現在のパスワードを維持)").c_str());
  b += "<label class=\"c\"><input type=\"checkbox\" id=\"sh\">パスワードを表示</label>";
  b += std::string("<label class=\"c\"><input type=\"checkbox\" name=\"open\" id=\"open\" value=\"1\"") +
       textIf(open, " checked") + ">パスワードなしのWi-Fi</label>";
  b += "<h2>サーバー</h2>";
  b += field("EPGStation", "epg", s.epg, "inputmode=\"url\" placeholder=\"192.168.1.10\" required", "IPアドレスだけでも入力可能 (ポートは8888)");
  b += field("Mirakurun (任意)", "mira", s.mirakurun, "inputmode=\"url\" placeholder=\"192.168.1.10\"", "入力するとチューナーの使用状況を表示します (ポートは40772)");
  const char* tokenNote = "プラグインの設定画面に出ている文字列";
  if (!s.tvToken.empty()) tokenNote = "登録済み (変えない場合は空欄)";
  b += "<h2>TVTestの操作 (任意)</h2><small>TVTestにWeb APIプラグイン (TVTest-WebAPI) が必要です</small>";
  b += field("TVTestのパソコン", "tvt", s.tvtest, "inputmode=\"url\" placeholder=\"192.168.1.20\"", "IPアドレスだけでも入力可能 (ポートは8765)");
  b += field("APIトークン", "tvtoken", "", "type=\"password\" autocomplete=\"off\"" + maxLength(MAX_TOKEN), tokenNote);
  b += "<h2>この本体のIPアドレス</h2>";
  b += std::string("<label class=\"c\"><input type=\"radio\" name=\"ipmode\" value=\"dhcp\"") + textIf(s.dhcp, " checked") + ">自動 (推奨)</label>";
  b += std::string("<label class=\"c\"><input type=\"radio\" name=\"ipmode\" value=\"static\"") + textIf(!s.dhcp, " checked") + ">固定する</label><div id=\"st\">";
  b += field("IPアドレス", "ip", s.ip, "inputmode=\"decimal\" placeholder=\"192.168.1.50\"", "");
  b += field("ゲートウェイ", "gw", s.gateway, "inputmode=\"decimal\" placeholder=\"192.168.1.1\"", "");
  b += field("サブネットマスク", "mask", s.mask, "inputmode=\"decimal\"", "");
  b += field("DNS", "dns", s.dns, "inputmode=\"decimal\"", "空欄ならゲートウェイと同じ") + "</div>";
  if (!running) b += display;
  b += "<h2>アップデート</h2>" + check("Wi-Fi経由のアップデートを許可する", "ota", s.ota);
  b += check("アップデートを自動的に確認する", "upcheck", s.updateCheck);
  b += field("アップデートのURL (任意)", "upurl", s.updateUrl, "inputmode=\"url\" placeholder=\"https://example.com/update.json\"" + maxLength(MAX_URL), "通常は空欄のまま");
  b += "<h2>警告</h2>" + field("空き容量がこれを下回ったら知らせる (GB)", "disk", std::to_string(s.diskWarnGB), "type=\"number\" " + range(0, MAX_DISK_WARN_GB), "");
  if (running) b += "<button class=\"go\">保存</button><small>Wi-Fiやサーバーを変えたときは再起動します</small></form><script>";
  else b += "<button class=\"go\">保存して再起動</button></form><script>";
  b += R"(
var $=function(i){return document.getElementById(i)};
document.querySelectorAll('.n').forEach(function(b){b.onclick=function(){$('ssid').value=b.dataset.s;$('open').checked=b.dataset.o=='1';if(b.dataset.o!='1')$('pass').focus()}});
$('sh').onchange=function(){var t='password';if(this.checked)t='text';$('pass').type=t};
$('pass').oninput=function(){if(this.value)$('open').checked=false};
function m(){var d='none';if(document.querySelector('[name=ipmode]:checked').value=='static')d='block';$('st').style.display=d}
document.querySelectorAll('[name=ipmode]').forEach(function(r){r.onchange=m});m();
</script>)";
  return shell(b);
}

// 保存後の進み具合。本体の再起動の画面と同じ並び
inline std::string restartSteps() {
  return "<h1>保存しました</h1><div class=\"s\" aria-hidden=\"true\"><b>CONFIG<br>SAVED</b><b>LINK<br>CLOSED</b><b>SYSTEM<br>REBOOT</b></div>"
         "<div class=\"m\" aria-hidden=\"true\"></div>";
}

// 設定モードでの保存後
inline std::string saved() {
  return shell(restartSteps() + "<p>本体が再起動します。スマホのWi-Fiを、元の接続先に戻してください。</p>"
               "<p>接続できないときは、本体の「設定」画面から設定し直してください。</p>");
}

// 通常動作中の保存後。本体の応答が戻ったら自動で表示
inline std::string restarting() {
  return restartSteps() + R"(<p id="m" role="status">本体が再起動しています。終わると自動で開きます。</p><p><a href="/">リモコンを開く</a></p><script>
var FIRST_MS=8000,RETRY_MS=2000,WAIT_MS=3000,LIMIT_MS=60000,start=Date.now();
function retry(){if(Date.now()-start<LIMIT_MS){setTimeout(probe,RETRY_MS);return}
document.getElementById('m').textContent='本体につながりません。IPアドレスが変わった場合は、本体の「ブラウザで設定」のQRから開いてください。'}
function probe(){var c=new AbortController(),t=setTimeout(function(){c.abort()},WAIT_MS);
fetch('/',{cache:'no-store',signal:c.signal}).then(function(r){clearTimeout(t);if(r.ok)location.replace('/');else retry()}).catch(function(){clearTimeout(t);retry()})}
setTimeout(probe,FIRST_MS);
</script>)";
}
}  // namespace setup_page
