#pragma once
// 情報の画面に出す、本体の識別情報と容量の取得
#include <Arduino.h>
#include <esp_mac.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <nvs.h>
#include <string>
#include "../device/board.h"
#include "../model/state.h"
#include "../network/clock.h"
#include "../network/ota.h"
#include "../ui/ui.h"

inline std::string macText(esp_mac_type_t type) {
  constexpr int BYTES = 6, BUFFER = 18;
  uint8_t mac[BYTES] = {};
  if (esp_read_mac(mac, type) != ESP_OK) return "不明";
  char text[BUFFER];
  snprintf(text, sizeof text, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return text;
}

// 起動中に変わらない項目。プログラムの大きさの取得は時間がかかるため、最初の1回だけ実行
inline Device readDevice() {
  Device d;
  d.version = ota::versionLabel();
  d.board = board::TITLE;
  d.certification = board::CERTIFICATION;
  d.certificationNumber = board::CERTIFICATION_NUMBER;
  d.host = std::string(ota::HOST) + ".local";
  d.timeServer = NTP_HOST;
  d.wifiMac = macText(ESP_MAC_WIFI_STA);
  d.btMac = macText(ESP_MAC_BT);
  d.program = ESP.getSketchSize();
  d.flash = ESP.getFlashChipSize();
  if (const esp_partition_t* slot = esp_ota_get_running_partition()) d.programMax = slot->size;
  const esp_partition_t* unused = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, nullptr);
  if (unused) d.flashUnused = unused->size;
  return d;
}

inline Device describeDevice() {
  static const Device fixed = readDevice();
  Device d = fixed;
  nvs_stats_t stats = {};
  if (nvs_get_stats(nullptr, &stats) == ESP_OK) {
    d.storeUsed = stats.used_entries;
    d.storeTotal = stats.total_entries;
  }
  d.heapFree = ESP.getFreeHeap();
  d.heap = ESP.getHeapSize();
  d.psramFree = ESP.getFreePsram();
  d.psram = ESP.getPsramSize();
  return d;
}
