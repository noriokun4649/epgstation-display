#pragma once
// 番組名の表示用の整形。フォントにない文字は、読める文字に置換
#include <cstdint>
#include <string>

namespace text {
// UTF-8の構成。先頭バイトの印と、続くバイトの印
constexpr uint8_t LEAD2 = 0xC0, LEAD3 = 0xE0, LEAD4 = 0xF0, LEAD5 = 0xF8, TRAIL = 0x80, TRAIL_MASK = 0xC0;
constexpr int TRAIL_BITS = 6;
constexpr uint32_t LOW_BITS = 0x3F, END1 = 0x80, END2 = 0x800, END3 = 0x10000;  // ENDは各バイト数で表せる範囲の次

inline void put(std::string& o, uint32_t u) {
  const auto trail = [&o](uint32_t bits) { o += (char)(TRAIL | (bits & LOW_BITS)); };
  if (u < END1) { o += (char)u; return; }
  if (u < END2) {
    o += (char)(LEAD2 | u >> TRAIL_BITS);
  } else {
    o += (char)(LEAD3 | u >> TRAIL_BITS * 2);
    trail(u >> TRAIL_BITS);
  }
  trail(u);
}

// 先頭バイトから求めた1文字のバイト数。不正なら0
inline int sequenceBytes(uint8_t lead) {
  constexpr int ONE = 1, TWO = 2, THREE = 3, FOUR = 4;
  if (lead < TRAIL) return ONE;
  if ((lead & LEAD3) == LEAD2) return TWO;
  if ((lead & LEAD4) == LEAD3) return THREE;
  if ((lead & LEAD5) == LEAD4) return FOUR;
  return 0;
}

struct Map { uint32_t from; const char* to; };
inline const char* replacement(uint32_t u) {
  static const Map table[] = {
    // 放送用の囲み文字
    {0x1F14A, "[HV]"}, {0x1F14C, "[SD]"}, {0x1F14D, "[SS]"}, {0x1F14E, "[PPV]"}, {0x1F13F, "[P]"},
    {0x1F146, "[W]"}, {0x1F19B, "[3D]"}, {0x1F19E, "[4K]"}, {0x1F19F, "[8K]"}, {0x1F200, "[ほか]"},
    {0x1F210, "[手]"}, {0x1F211, "[字]"}, {0x1F212, "[双]"}, {0x1F213, "[デ]"}, {0x1F214, "[二]"},
    {0x1F215, "[多]"}, {0x1F216, "[解]"}, {0x1F217, "[天]"}, {0x1F218, "[交]"}, {0x1F219, "[映]"},
    {0x1F21A, "[無]"}, {0x1F21B, "[料]"}, {0x1F21C, "[前]"}, {0x1F21D, "[後]"}, {0x1F21E, "[再]"},
    {0x1F21F, "[新]"}, {0x1F220, "[初]"}, {0x1F221, "[終]"}, {0x1F222, "[生]"}, {0x1F223, "[販]"},
    {0x1F224, "[声]"}, {0x1F225, "[吹]"}, {0x3299, "[秘]"},
    {0x1F131, "[B]"}, {0x1F13D, "[N]"}, {0x1F142, "[S]"}, {0x1F14B, "[MV]"}, {0x26BF, "[鍵]"},
    // フォントにない文字
    {0x2015, "—"}, {0xFF3C, "\\"}, {0xFF5E, "〜"}, {0x2049, "!?"}, {0x203C, "!!"}, {0x2122, "TM"},
    {0x246F, "(16)"}, {0x2470, "(17)"}, {0x2471, "(18)"}, {0x2472, "(19)"}, {0x2473, "(20)"},
    {0x3231, "(株)"}, {0x24C7, "(R)"}, {0x2764, "♥"}, {0x2728, "☆"},
    {0x9AD9, "高"}, {0xFA11, "崎"}, {0x6FF5, "濱"}, {0x5F45, "〓"}, {0xFE0F, ""}, {0x200D, ""}};
  for (auto& m : table) if (m.from == u) return m.to;
  return nullptr;
}

inline std::string normalize(const char* s) {
  constexpr uint32_t VOICED = 1, HALF_VOICED = 2;  // 濁点と半濁点の付いた文字までの差
  // 半角カナ U+FF61..FF9D → 全角
  static const uint16_t kana[] = {
    0x3002, 0x300C, 0x300D, 0x3001, 0x30FB, 0x30F2, 0x30A1, 0x30A3, 0x30A5, 0x30A7, 0x30A9, 0x30E3,
    0x30E5, 0x30E7, 0x30C3, 0x30FC, 0x30A2, 0x30A4, 0x30A6, 0x30A8, 0x30AA, 0x30AB, 0x30AD, 0x30AF,
    0x30B1, 0x30B3, 0x30B5, 0x30B7, 0x30B9, 0x30BB, 0x30BD, 0x30BF, 0x30C1, 0x30C4, 0x30C6, 0x30C8,
    0x30CA, 0x30CB, 0x30CC, 0x30CD, 0x30CE, 0x30CF, 0x30D2, 0x30D5, 0x30D8, 0x30DB, 0x30DE, 0x30DF,
    0x30E0, 0x30E1, 0x30E2, 0x30E4, 0x30E6, 0x30E8, 0x30E9, 0x30EA, 0x30EB, 0x30EC, 0x30ED, 0x30EF, 0x30F3};
  constexpr uint32_t SPACE = 0x20, KANA_FIRST = 0xFF61, KANA_LAST = 0xFF9D, DAKUTEN = 0xFF9E, HANDAKUTEN = 0xFF9F;
  constexpr uint32_t KA = 0x30AB, TO = 0x30C8, HA = 0x30CF, HO = 0x30DB, U = 0x30A6, VU = 0x30F4;
  constexpr uint8_t LEAD_MASK = 0xFF;
  std::string o;
  uint32_t prev = 0;   // 直前の半角カナ (濁点の合成用)
  size_t prevPos = 0;
  const uint8_t* p = (const uint8_t*)s;
  while (*p) {
    const int n = sequenceBytes(*p);
    if (!n) { ++p; continue; }
    uint32_t u = *p;
    if (n > 1) u &= LEAD_MASK >> (n + 1);
    bool bad = false;
    for (int i = 1; i < n; ++i) {
      if ((p[i] & TRAIL_MASK) != TRAIL) { bad = true; break; }
      u = u << TRAIL_BITS | (p[i] & LOW_BITS);
    }
    if (bad) { ++p; continue; }
    p += n;
    if (u < SPACE) { o += ' '; prev = 0; continue; }
    if (u >= KANA_FIRST && u <= KANA_LAST) { prev = kana[u - KANA_FIRST]; prevPos = o.size(); put(o, prev); continue; }
    if (u == DAKUTEN || u == HANDAKUTEN) {
      const bool ha = prev >= HA && prev <= HO;
      const bool daku = (prev >= KA && prev <= TO) || ha;
      uint32_t c = 0;
      if (u == DAKUTEN && prev == U) c = VU;
      else if (u == DAKUTEN && daku) c = prev + VOICED;
      else if (u == HANDAKUTEN && ha) c = prev + HALF_VOICED;
      if (c) { o.resize(prevPos); put(o, c); }
      else if (u == DAKUTEN) o += "゛";
      else o += "゜";
      prev = 0;
      continue;
    }
    prev = 0;
    if (const char* r = replacement(u)) o += r;
    else if (u < END3) put(o, u);   // 絵文字など表示できないものは省略
  }
  return o;
}
}  // namespace text
