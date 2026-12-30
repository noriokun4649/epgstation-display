#pragma once
// 局ロゴの取得と保持。1局につき1回だけ取得し、電源を切るまで本体に保持
#include <Arduino.h>
#include <HTTPClient.h>
#include <map>
#include <memory>
#include "../model/shared.h"
#include "../ui/ui.h"

class LogoStore {
  std::map<int64_t, std::shared_ptr<const Logo>> logos_;  // ロゴのない局はnullptr

 public:
  std::shared_ptr<const Logo> get(int64_t channelId) {
    constexpr int CONNECT_MS = 2000, READ_MS = 4000;
    if (!channelId) return nullptr;
    const auto known = logos_.find(channelId);
    if (known != logos_.end()) return known->second;
    HTTPClient http;
    http.useHTTP10(true);
    http.setConnectTimeout(CONNECT_MS);
    http.setTimeout(READ_MS);
    if (!http.begin((cfg.epg + "/api/channels/" + std::to_string(channelId) + "/logo").c_str())) return nullptr;
    const int code = http.GET();
    std::shared_ptr<const Logo> logo;
    if (code == HTTP_CODE_OK) {
      const String body = http.getString();
      logo = ui::decodeLogo((const uint8_t*)body.c_str(), body.length(), ui::BG);
    }
    http.end();
    if (code > 0) logos_[channelId] = logo;  // 接続の失敗は、次の更新で再取得
    return logo;
  }
  // 取得済みのロゴだけの反映。未取得の局があればfalse
  bool applyKnown(Program& p) const {
    if (!p.channelId) return true;
    const auto known = logos_.find(p.channelId);
    if (known == logos_.end()) return false;
    p.logo = known->second;
    return true;
  }
};
