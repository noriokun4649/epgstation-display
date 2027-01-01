#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>

struct Logo { std::vector<uint16_t> pixels, half; };  // 局ロゴ。大きさはui::LOGO_WとLOGO_H。halfは縦横が半分

struct Program {
  std::shared_ptr<const Logo> logo;  // 取得前とロゴのない局はnullptr
  std::string name;
  std::string ch;      // 大きく出す短い局番号 "BS101" "CH 8"
  std::string station; // 放送局名
  int64_t start = 0;   // 秒 (UNIX時刻)
  int64_t end = 0;
  int64_t id = 0;        // 録画または予約のID
  int64_t channelId = 0; // EPGStationのチャンネルID。0は不明
};

// 放送の種類。並びは一覧の切替の順
enum Band { BAND_GR, BAND_BS, BAND_CS, BAND_COUNT };
using OnAir = std::array<std::vector<Program>, BAND_COUNT>;

// チューナーの利用者 (Mirakurunの接続1本)
struct TunerUser {
  int priority = 0;
  bool internal = false;    // EPG取得などMirakurun自身の利用
  bool program = false;     // 番組単位の接続 (録画)
  int64_t networkId = 0;
  int64_t serviceId = 0;    // 0はチャンネル単位の接続
  std::string type;         // "GR" "BS" など
  std::string channel;      // 物理チャンネル
  std::string channelName;  // Mirakurunに設定した名前
  int64_t drops = 0;
};

struct Tuner {
  bool busy = false;
  bool fault = false;
  std::vector<TunerUser> users;
  std::string name;
  std::string types;     // "GR" "BS CS" など
  std::string use;       // 用途。空なら未使用
  std::string station;
  int64_t drops = 0;     // 今の接続でのドロップ数
};

struct Recorded { Program program; int64_t drops = -1; };  // dropsが負なら記録なし
struct Disk  { std::string name; int64_t avail = 0, total = 0; };

struct TvChannel {
  int space = 0, index = 0, serviceId = 0;
  int64_t channelId = 0;
  std::string name, group;     // groupは "地上デジタル" など
};

// TVTestの状態
struct TvState {
  bool enabled = false;        // 設定済みか
  bool ok = false;             // 直前の通信に成功したか
  std::string driver, name, error;
  int64_t channelId = 0;
  int volume = 0;
  bool mute = false, fullscreen = false, caption = false;
  std::shared_ptr<const std::vector<TvChannel>> channels;  // 選局できる局
};

// インターネット上の更新情報の確認結果
enum ReleaseState { RELEASE_NONE, RELEASE_CHECKING, RELEASE_LATEST, RELEASE_FOUND, RELEASE_ERROR };
struct Release {
  ReleaseState state = RELEASE_NONE;
  std::string version, file, digest, signature, error;
  int size = 0;
  int64_t checkedAt = 0;
};

// microSDの状態。確認前と非対応のボードではCARD_UNKNOWN
enum CardState { CARD_UNKNOWN, CARD_NONE, CARD_READY };

// 接続先の情報。接続中のログ用で、空と0は不明
struct Link {
  std::string ssid, ip, gateway, epgHost, epgVersion, mirakurunVersion, clockSource;
  std::string mask, dns;
  std::string wifiError;  // 最後に切断された理由
  int wifiChannel = 0, channels = 0;
  int epgCode = 0;        // EPGStationの最後の応答。負の値は応答なし
};

// 本体の識別情報と容量 (バイト)。情報の画面を開いている間だけ取得
struct Device {
  std::string certificationNumber;  // 空なら、マークの表示なし
  std::string version, board, certification, host, timeServer, wifiMac, btMac;
  uint32_t program = 0, programMax = 0;       // 本体プログラムの大きさと、入る上限
  uint32_t flash = 0, flashUnused = 0;
  uint32_t storeUsed = 0, storeTotal = 0;     // 設定の保存領域の件数
  uint32_t heapFree = 0, heap = 0, psramFree = 0, psram = 0;
};

struct State {
  Link link;
  Device device;
  Release release;
  TvState tv;
  std::vector<Program> recs;      // 録画中
  std::vector<Program> watches;   // 視聴中 (番組情報がなければstartとendは0)
  std::vector<Program> reserves;  // これからの予約 (開始順)
  std::vector<Recorded> recorded; // 録画済み (新しい順)
  OnAir onAir;                    // 種類別の放送中 (一覧を開いたときだけ取得)
  std::vector<Tuner> tuners;
  std::vector<Disk> disks;
  int conflicts = 0;              // 競合している予約の数
  int encoding = 0;               // 実行中のエンコード数
  int encodePercent = -1;
  bool wifi = false;
  bool timeReady = false;         // 時刻合わせの段階が済んだか。時刻が合わないまま続行した場合を含む
  bool epgOk = false;             // EPGStationに接続できているか
  bool loaded = false;            // 一度でも取得できたか
  bool offline = false;           // 取得後の切断が続いているか
  bool wifiLost = false;          // Wi-Fiの切断が長く、すぐには戻らないと判断したか
  bool epgLost = false;           // 同じく、EPGStationの判断
  int64_t diskWarnBytes = 0;
  int rssi = 0;                   // Wi-Fiの強さ (dBm)。0は不明
  int chipTemp = 0;               // チップの温度 (℃)
  int card = CARD_UNKNOWN;        // CardStateの値
  int64_t cardBytes = 0;
};

inline bool diskLow(const State& s) {
  for (const Disk& d : s.disks) if (d.avail < s.diskWarnBytes) return true;
  return false;
}
