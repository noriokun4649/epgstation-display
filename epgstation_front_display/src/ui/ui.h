#pragma once
// 画面描画の入口。横(320x172)と縦(172x320)の両方に対応。スプライトへの描画のみで、PC上でも確認可能
#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>
#include "../model/settings.h"
#include "../model/state.h"
#include "base.h"
#include "pages/boot.h"
#include "pages/clock.h"
#include "pages/front.h"
#include "pages/info.h"
#include "pages/menu.h"
#include "pages/notice.h"
#include "pages/portal.h"
#include "pages/programs.h"
#include "pages/release.h"
#include "pages/restart.h"
#include "pages/settings.h"
#include "pages/setup_hold.h"
#include "pages/status.h"
#include "pages/tuners.h"
#include "pages/tvtest.h"
#include "pages/updating.h"
#include "pages/web.h"
#include "view.h"

namespace ui {
// 順番に切り替える場合の、待機中の画面
inline int idlePage(int idle, uint32_t ms) {
  constexpr uint32_t ROTATE_MS = 15000;
  static constexpr int PAGES[] = {FRONT, RESERVES, RECORDED, CLOCK};
  if (idle == IDLE_CLOCK) return CLOCK;
  if (idle == IDLE_ROTATE) return PAGES[ms / ROTATE_MS % (sizeof PAGES / sizeof PAGES[0])];
  return FRONT;
}

inline void draw(LGFX_Sprite& g, const View& v, const State& s, int64_t now, bool timeOk,
                 uint32_t ms, const std::string& ip, const Settings& cfg) {
  g.fillScreen(BG);
  if (v.page != WEB) webIntro.close();
  if (v.page == MENU) menu(g, v, s);
  else if (v.page == WEB) webGuide(g, ip, s.wifi, ms, webIntro.elapsed(ms));
  else if (v.page == RESERVES) reserves(g, v, s, now, timeOk, ms, cfg.scroll);
  else if (v.page == RECORDED) recorded(g, v, s, now, timeOk, ms, cfg.scroll);
  else if (v.page == ONAIR) onAir(g, v, s, now, timeOk, ms, cfg.scroll);
  else if (v.page == TVTEST) tv(g, s, clockText(now, timeOk), ms);
  else if (v.page == TUNERS) tuners(g, s, now, timeOk, ms);
  else if (v.page == CLOCK) clock(g, s, now, timeOk, ms);
  else if (v.page == STATUS) status(g, v, s, clockText(now, timeOk), ms);
  else if (v.page == SETTINGS) settings(g, cfg, s, clockText(now, timeOk));
  else if (v.page == INFO) info(g, v, s, cfg, clockText(now, timeOk), ms);
  else if (v.page == CERTIFICATION) certification(g, s.device, clockText(now, timeOk));
  else if (v.page == RESET) resetPage(g, v.confirming, clockText(now, timeOk), ms);
  else if (v.page == UPDATE) releasePage(g, s.release, timeOk, ms);
  else front(g, v, s, now, timeOk, ms, cfg.scroll);
}
}  // namespace ui
