#pragma once
// 前面とチューナー画面で共通の、チューナーの表示名と色
#include <cstdint>
#include <string>
#include "../model/state.h"
#include "base.h"

namespace ui {
// チューナーの状態の表示名と色
struct TunerLook { std::string text; uint32_t color; };
inline TunerLook tunerLook(const Tuner& t) {
  if (t.fault) return {"故障", RED};
  if (t.use == "録画") return {t.use, RED};
  if (t.use == "視聴") return {t.use, ON};
  if (!t.use.empty()) return {t.use, AMBER};
  if (t.busy) return {"使用中", ON};
  return {"空き", OFF};
}
}  // namespace ui
