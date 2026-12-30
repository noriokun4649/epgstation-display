#pragma once
// ホスト名からIPアドレスへの変換。コアのhostByNameは、ほかの問い合わせの途中で呼ぶと異常終了することがあるため不使用
#include <Arduino.h>
#include <IPAddress.h>
#include <lwip/netdb.h>

inline bool resolve(const char* host, IPAddress& address) {
  if (address.fromString(host)) return true;
  addrinfo hints = {}, *found = nullptr;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  if (lwip_getaddrinfo(host, nullptr, &hints, &found) != 0 || !found) return false;
  address = IPAddress(((const sockaddr_in*)found->ai_addr)->sin_addr.s_addr);
  lwip_freeaddrinfo(found);
  return true;
}
