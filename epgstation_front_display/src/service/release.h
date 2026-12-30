#pragma once
// インターネット上の更新情報 (update.json) の読み取りと検査 (通信と保存には依存なし)
//   {"version":"1.2.0","boards":{"waveshare":{"file":"xxx.bin","size":123,"sha256":"...","signature":"..."}}}
// signatureは、signedText()の内容に対するECDSA P-256 (SHA-256) の署名 (rとsの連結、16進数)
#include <ArduinoJson.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include "../model/state.h"

namespace release {
constexpr const char* APP_ID = "epgstation-display";
constexpr size_t DIGEST_CHARS = 64, SIGNATURE_CHARS = 128;

constexpr size_t VERSION_PARTS = 3;
using Version = std::array<int, VERSION_PARTS>;
inline bool parseVersion(const std::string& text, Version& v) {
  constexpr size_t MAX_CHARS = 14;
  if (text.empty() || text.size() > MAX_CHARS) return false;
  int end = 0;
  const bool plain = text.find_first_not_of("0123456789.") == std::string::npos;
  return plain && sscanf(text.c_str(), "%4d.%4d.%4d%n", &v[0], &v[1], &v[2], &end) == (int)v.size() &&
         end == (int)text.size();
}
inline bool newer(const std::string& candidate, const std::string& current) {
  Version a, b;
  return parseVersion(candidate, a) && parseVersion(current, b) && a > b;
}

inline bool isHex(const std::string& s, size_t size) {
  return s.size() == size && s.find_first_not_of("0123456789abcdef") == std::string::npos;
}

// URLのホスト名
inline std::string hostOf(const std::string& url) {
  static const std::string MARK = "://";
  const size_t mark = url.find(MARK);
  if (mark == std::string::npos) return "";
  const size_t from = mark + MARK.size();
  return url.substr(from, url.find_first_of(":/?", from) - from);
}

// 同じ場所にあるファイルの名前だけを許可
inline bool isFileName(const std::string& s) {
  constexpr size_t MAX_CHARS = 100;
  return !s.empty() && s.size() <= MAX_CHARS && s.front() != '.' &&
         std::all_of(s.begin(), s.end(), [](unsigned char c) { return isalnum(c) || c == '.' || c == '-' || c == '_'; });
}

// 更新情報と同じ場所にあるファイルのURL
inline std::string fileUrl(const std::string& infoUrl, const std::string& file) {
  const std::string base = infoUrl.substr(0, infoUrl.find('?'));
  return base.substr(0, base.rfind('/') + 1) + file;
}

// 別のボード用や古い版への差し替えを防ぐため、すべての項目が署名の対象
inline std::string signedText(const Release& r, const std::string& board) {
  return std::string(APP_ID) + "\n" + board + "\n" + r.version + "\n" + std::to_string(r.size) + "\n" + r.digest;
}

// 戻り値はエラー文 (空なら成功)
template <class In> std::string parse(In& in, const std::string& board, Release& r) {
  JsonDocument filter, doc;
  filter["version"] = true;
  filter["boards"][board] = true;
  if (deserializeJson(doc, in, DeserializationOption::Filter(filter))) return "アップデート情報を読み取れません";
  const JsonObjectConst item = doc["boards"][board];
  if (item.isNull()) return "この機種用のアップデートがありません";
  r.version = doc["version"] | "";
  r.file = item["file"] | "";
  r.digest = item["sha256"] | "";
  r.signature = item["signature"] | "";
  r.size = item["size"] | 0;
  Version v;
  if (!parseVersion(r.version, v) || !isFileName(r.file) || !isHex(r.digest, DIGEST_CHARS) ||
      !isHex(r.signature, SIGNATURE_CHARS) || r.size <= 0) return "アップデート情報が正しくありません";
  return "";
}
}  // namespace release
