#pragma once
// SHA-256、HMAC、署名の検証。PSA Crypto APIを使用
#include <psa/crypto.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace crypto {
constexpr size_t SHA_BYTES = 32;
using Digest = std::array<uint8_t, SHA_BYTES>;

// 乱数と鍵の管理の準備。2回目以降は処理なし
inline bool ready() { return psa_crypto_init() == PSA_SUCCESS; }

// 分割したデータのSHA-256。途中で失敗した場合、finishはfalse
class Sha256 {
  psa_hash_operation_t operation_ = PSA_HASH_OPERATION_INIT;
  bool ok_ = false;

 public:
  Sha256() = default;
  Sha256(const Sha256&) = delete;
  Sha256& operator=(const Sha256&) = delete;
  ~Sha256() { psa_hash_abort(&operation_); }

  void start() {
    psa_hash_abort(&operation_);
    ok_ = ready() && psa_hash_setup(&operation_, PSA_ALG_SHA_256) == PSA_SUCCESS;
  }
  void update(const uint8_t* data, size_t size) {
    ok_ = ok_ && psa_hash_update(&operation_, data, size) == PSA_SUCCESS;
  }
  bool finish(Digest& out) {
    size_t length = 0;
    ok_ = ok_ && psa_hash_finish(&operation_, out.data(), out.size(), &length) == PSA_SUCCESS && length == out.size();
    return ok_;
  }
};

// 一時的な鍵の登録。破棄と同時に消去
class Key {
  psa_key_id_t id_ = PSA_KEY_ID_NULL;
  bool ok_ = false;

 public:
  Key(psa_key_type_t type, psa_key_usage_t usage, psa_algorithm_t algorithm, const uint8_t* data, size_t size) {
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, type);
    psa_set_key_usage_flags(&attributes, usage);
    psa_set_key_algorithm(&attributes, algorithm);
    ok_ = ready() && psa_import_key(&attributes, data, size, &id_) == PSA_SUCCESS;
  }
  Key(const Key&) = delete;
  Key& operator=(const Key&) = delete;
  ~Key() { if (ok_) psa_destroy_key(id_); }
  bool ok() const { return ok_; }
  psa_key_id_t id() const { return id_; }
};

inline bool hmacSha256(const std::string& key, const std::string& text, Digest& out) {
  constexpr psa_algorithm_t ALGORITHM = PSA_ALG_HMAC(PSA_ALG_SHA_256);
  const Key k(PSA_KEY_TYPE_HMAC, PSA_KEY_USAGE_SIGN_MESSAGE, ALGORITHM, (const uint8_t*)key.data(), key.size());
  size_t length = 0;
  return k.ok() && psa_mac_compute(k.id(), ALGORITHM, (const uint8_t*)text.data(), text.size(), out.data(), out.size(),
                                   &length) == PSA_SUCCESS && length == out.size();
}

// ECDSA P-256とSHA-256の署名。公開鍵は非圧縮の点、署名はrとsの連結
inline bool verifyP256(const std::vector<uint8_t>& publicKey, const std::string& text, const std::vector<uint8_t>& signature) {
  constexpr psa_algorithm_t ALGORITHM = PSA_ALG_ECDSA(PSA_ALG_SHA_256);
  const Key k(PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1), PSA_KEY_USAGE_VERIFY_MESSAGE, ALGORITHM,
              publicKey.data(), publicKey.size());
  return k.ok() && psa_verify_message(k.id(), ALGORITHM, (const uint8_t*)text.data(), text.size(), signature.data(),
                                      signature.size()) == PSA_SUCCESS;
}
}  // namespace crypto
