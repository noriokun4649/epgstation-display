#pragma once
// ハードウェア定義。ビルド時に選んだボードで切り替え
//   Waveshare ESP32-S3-Touch-LCD-1.47 (既定): ピンと液晶の初期化値は公式サンプルに準拠
//   Seeed XIAO 1.47インチ タッチディスプレイ (XIAO_ESP32S3_PLUS): 同じく公式ライブラリ Seeed_GFX2 に準拠
#include <Arduino.h>
#include <Wire.h>
#include <driver/sdmmc_host.h>
#include <sdmmc_cmd.h>
#include <LovyanGFX.hpp>
#include "log.h"

namespace board {
#ifdef ARDUINO_XIAO_ESP32S3_PLUS
constexpr const char* NAME = "xiao", *TITLE = "Seeed XIAO 1.47";
constexpr const char* CERTIFICATION = "タップで表示";
constexpr const char* CERTIFICATION_NUMBER = "222-257138";  // 搭載モジュール (XIAO ESP32-S3 Plus) に印字された番号
constexpr int LCD_SCLK = 7, LCD_MOSI = 9, LCD_CS = 3, LCD_DC = 4, LCD_RST = 13, LCD_BL = 12;
constexpr int I2C_SDA = 5, I2C_SCL = 6;
constexpr int SD_CS = 43;               // 液晶とSPIを共用。使わない間はHIGH
constexpr int SD_CLK = -1, SD_CMD = -1, SD_D0 = -1;  // SPI接続のためSDMMCの検査は対象外
constexpr int BATTERY = -1;
constexpr bool SHARED_RESET = true;     // タッチのRSTは液晶と共用
constexpr int TP_PINS[2] = {-1, -1};
constexpr bool INVERT = false, RGB_ORDER = false;
constexpr int BUTTON_NEXT = 11, BUTTON_BACK = 42;  // USR1、USR2
#else
constexpr const char* NAME = "waveshare", *TITLE = "Waveshare 1.47";
constexpr const char* CERTIFICATION = "なし (特例の届出が必要)";
constexpr const char* CERTIFICATION_NUMBER = "";
constexpr int LCD_SCLK = 38, LCD_MOSI = 39, LCD_CS = 21, LCD_DC = 45, LCD_RST = 40, LCD_BL = 46;
constexpr int I2C_SDA = 42, I2C_SCL = 41;
// 公式サンプル間でRSTとINTの番号が逆のため、両方を試して判別
constexpr int TP_PINS[2] = {47, 48};
constexpr int SD_CS = -1;
constexpr int SD_CLK = 16, SD_CMD = 15, SD_D0 = 17;
constexpr int BATTERY = 12;              // 電池の電圧の3分の1
constexpr bool SHARED_RESET = false;
constexpr bool INVERT = true, RGB_ORDER = true;
constexpr int BUTTON_NEXT = -1, BUTTON_BACK = -1;
#endif
constexpr int BUTTON = 0;  // BOOT
constexpr int PANEL_W = 172, PANEL_H = 320, MEMORY_W = 240, OFFSET_X = 34;
constexpr uint32_t SPI_HZ = 40000000, PWM_HZ = 5000, I2C_HZ = 100000;
constexpr int PWM_CHANNEL = 7;
constexpr int ROTATION_MASK = 3;

// microSDの検出と容量の取得。読み書きなし。カードがなければESP_ERR_TIMEOUT
inline esp_err_t findCard(uint64_t& bytes) {
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
  slot.clk = (gpio_num_t)SD_CLK;
  slot.cmd = (gpio_num_t)SD_CMD;
  slot.d0 = (gpio_num_t)SD_D0;
  slot.width = 1;
  slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
  host.flags = SDMMC_HOST_FLAG_1BIT;
  esp_err_t error = sdmmc_host_init();
  if (error != ESP_OK) return error;
  sdmmc_card_t card = {};
  error = sdmmc_host_init_slot(host.slot, &slot);
  if (error == ESP_OK) error = sdmmc_card_init(&host, &card);
  if (error == ESP_OK) bytes = (uint64_t)card.csd.capacity * card.csd.sector_size;
  sdmmc_host_deinit();
  return error;
}
}  // namespace board

#ifdef ARDUINO_XIAO_ESP32S3_PLUS
struct Panel : public lgfx::Panel_GC9xxx {
 protected:
  // Seeed_GFX2のST7789互換の手順
  const uint8_t* getInitCommands(uint8_t listno) const override {
    static constexpr uint8_t list0[] = {
      0x11, 0 + CMD_INIT_DELAY, 120,
      0x13, 0,
      0xB6, 2, 0x0A, 0x82,
      0xB0, 2, 0x00, 0xE0,
      0x3A, 1 + CMD_INIT_DELAY, 0x55, 10,
      0xB2, 5, 0x0C, 0x0C, 0x00, 0x33, 0x33,
      0xB7, 1, 0x35,
      0xBB, 1, 0x28,
      0xC0, 1, 0x0C,
      0xC2, 2, 0x01, 0xFF,
      0xC3, 1, 0x10,
      0xC4, 1, 0x20,
      0xC6, 1, 0x0F,
      0xD0, 2, 0xA4, 0xA1,
      0xE0, 14, 0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x32, 0x44, 0x42, 0x06, 0x0E, 0x12, 0x14, 0x17,
      0xE1, 14, 0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x31, 0x54, 0x47, 0x0E, 0x1C, 0x17, 0x1B, 0x1E,
      0x29, 0 + CMD_INIT_DELAY, 120,
      0xFF, 0xFF,
    };
    if (listno == 0) return list0;
    return nullptr;
  }
  uint8_t getMadCtl(uint8_t r) const override {
    static constexpr uint8_t TABLE[] = {MAD_MX, MAD_MV, MAD_MY, MAD_MX | MAD_MY | MAD_MV};
    return TABLE[r & board::ROTATION_MASK];
  }
};
#else
struct Panel : public lgfx::Panel_GC9xxx {
 protected:
  const uint8_t* getInitCommands(uint8_t listno) const override {
    static constexpr uint8_t list0[] = {
      0x11, 0 + CMD_INIT_DELAY, 120,
      0xDF, 2, 0x98, 0x53,
      0xB2, 1, 0x23,
      0xB7, 4, 0x00, 0x47, 0x00, 0x6F,
      0xBB, 6, 0x1C, 0x1A, 0x55, 0x73, 0x63, 0xF0,
      0xC0, 2, 0x44, 0xA4,
      0xC1, 1, 0x16,
      0xC3, 8, 0x7D, 0x07, 0x14, 0x06, 0xCF, 0x71, 0x72, 0x77,
      0xC4, 12, 0x00, 0x00, 0xA0, 0x79, 0x0B, 0x0A, 0x16, 0x79, 0x0B, 0x0A, 0x16, 0x82,
      0xC8, 32,
        0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
        0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
      0xD0, 5, 0x04, 0x06, 0x6B, 0x0F, 0x00,
      0xD7, 2, 0x00, 0x30,
      0xE6, 1, 0x14,
      0xDE, 1, 0x01,
      0xB7, 5, 0x03, 0x13, 0xEF, 0x35, 0x35,
      0xC1, 3, 0x14, 0x15, 0xC0,
      0xC2, 2, 0x06, 0x3A,
      0xC4, 2, 0x72, 0x12,
      0xBE, 1, 0x00,
      0xDE, 1, 0x02,
      0xE5, 3, 0x00, 0x02, 0x00,
      0xE5, 3, 0x01, 0x02, 0x00,
      0xDE, 1, 0x00,
      0x35, 1, 0x00,
      0x3A, 1, 0x05,
      0xDE, 1, 0x02,
      0xE5, 3, 0x00, 0x02, 0x00,
      0xDE, 1, 0x00,
      0x29, 0 + CMD_INIT_DELAY, 10,
      0xFF, 0xFF,
    };
    if (listno == 0) return list0;
    return nullptr;
  }
  uint8_t getColMod(uint8_t bpp) const override {
    constexpr uint8_t COLOR_18BIT = 0x66, COLOR_16BIT = 0x05, BPP16 = 16;
    if (bpp > BPP16) return COLOR_18BIT;
    return COLOR_16BIT;
  }
};
#endif

class LGFX : public lgfx::LGFX_Device {
  Panel panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
 public:
  LGFX() {
    _brightness = 0;  // 最初の画面を送るまで消灯
    { auto c = bus.config();
      c.spi_host = SPI2_HOST; c.spi_mode = 0; c.freq_write = board::SPI_HZ;
      c.spi_3wire = true; c.use_lock = true; c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk = board::LCD_SCLK; c.pin_mosi = board::LCD_MOSI;
      c.pin_miso = -1; c.pin_dc = board::LCD_DC;
      bus.config(c); panel.setBus(&bus); }
    { auto c = panel.config();
      c.pin_cs = board::LCD_CS; c.pin_rst = board::LCD_RST; c.pin_busy = -1;
      c.memory_width = board::MEMORY_W; c.memory_height = board::PANEL_H;
      c.panel_width = board::PANEL_W; c.panel_height = board::PANEL_H;
      c.offset_x = board::OFFSET_X; c.offset_y = 0;
      c.readable = false; c.invert = board::INVERT; c.rgb_order = board::RGB_ORDER; c.bus_shared = false;
      panel.config(c); }
    { auto c = light.config();
      c.pin_bl = board::LCD_BL; c.freq = board::PWM_HZ; c.pwm_channel = board::PWM_CHANNEL; c.invert = false;
      light.config(c); panel.setLight(&light); }
    setPanel(&panel);
  }
};

// AXS5106L 静電容量タッチ (I2C 0x63)
class Touch {
  static constexpr uint8_t ADDR = 0x63;
  static constexpr uint8_t REG_TOUCH = 0x01, REG_ID = 0x08;
  static constexpr size_t ID_BYTES = 3;
  bool ok_ = false;

  bool readReg(uint8_t reg, uint8_t* buf, size_t n) {
    Wire.beginTransmission(ADDR);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom((int)ADDR, (int)n) != (int)n) return false;
    return Wire.readBytes(buf, n) == n;
  }

 public:
  int rot = 1;  // 画面の回転 (lcd.setRotationと同じ値)
  bool begin() {
    Wire.begin(board::I2C_SDA, board::I2C_SCL, board::I2C_HZ);
    constexpr uint16_t TIMEOUT_MS = 20;
    constexpr uint32_t RESET_MS = 200, BOOT_MS = 300;
    Wire.setTimeOut(TIMEOUT_MS);
    if (board::SHARED_RESET) {  // 液晶の初期化でリセット済み。立ち上がりの待機のみ
      constexpr int TRIES = 10, RETRY_MS = 50;
      uint8_t id[ID_BYTES];
      for (int i = 0; i < TRIES && !ok_; ++i) {
        ok_ = readReg(REG_ID, id, sizeof id);
        if (!ok_) delay(RETRY_MS);
      }
      return ok_;
    }
    constexpr int PIN_COUNT = sizeof board::TP_PINS / sizeof board::TP_PINS[0];
    for (int i = 0; i < PIN_COUNT && !ok_; ++i) {
      const int rst = board::TP_PINS[i], other = board::TP_PINS[1 - i];
      pinMode(other, INPUT_PULLUP);
      digitalWrite(rst, HIGH);
      pinMode(rst, OUTPUT_OPEN_DRAIN);  // 相手がINT出力でも衝突しないようLOWだけ駆動
      digitalWrite(rst, LOW);  delay(RESET_MS);
      // このピンが本当にRSTなら、LOWの間は応答なし
      uint8_t id[ID_BYTES];
      const bool wasReset = !readReg(REG_ID, id, sizeof id);
      pinMode(rst, INPUT_PULLUP); delay(BOOT_MS);
      ok_ = wasReset && readReg(REG_ID, id, sizeof id);
      LOG("[touch] ok=%d RST=GPIO%d ID=%02X%02X%02X\n", ok_, rst, id[0], id[1], id[2]);
    }
    if (!ok_) { uint8_t id[ID_BYTES]; ok_ = readReg(REG_ID, id, sizeof id); }  // リセットなしで動いている場合
    return ok_;
  }

  // 触れていれば true。座標は画面の向きに合わせて変換済み
  bool read(int& x, int& y) {
    if (!ok_) return false;
    // 応答: 1=点の数 2-3=X 4-5=Y (上位は下4ビットのみ)
    constexpr size_t BYTES = 14, COUNT = 1, X_HIGH = 2, X_LOW = 3, Y_HIGH = 4, Y_LOW = 5;
    constexpr uint8_t LOW_BITS = 0x0F;
    constexpr int BYTE_BITS = 8, LAST_X = board::PANEL_W - 1, LAST_Y = board::PANEL_H - 1;
    enum { TALL, WIDE, TALL_FLIPPED };
    uint8_t d[BYTES];
    if (!readReg(REG_TOUCH, d, sizeof d) || (d[COUNT] & LOW_BITS) == 0) return false;
    const int rx = (d[X_HIGH] & LOW_BITS) << BYTE_BITS | d[X_LOW], ry = (d[Y_HIGH] & LOW_BITS) << BYTE_BITS | d[Y_LOW];
    if (rx > LAST_X || ry > LAST_Y) return false;
    switch (rot & board::ROTATION_MASK) {
      case TALL: x = LAST_X - rx; y = ry; break;
      case WIDE: x = ry; y = rx; break;
      case TALL_FLIPPED: x = rx; y = LAST_Y - ry; break;
      default: x = LAST_Y - ry; y = LAST_X - rx; break;
    }
    return true;
  }
};
