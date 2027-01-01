#pragma once
// 開発用のログ。DEBUG_LOGを定義したビルド (tools/flash.ps1 -DebugLog) だけで、USBのシリアルに出力
#include <Arduino.h>

#ifdef DEBUG_LOG
#define LOG(...) Serial.printf(__VA_ARGS__)
#else
#define LOG(...) do {} while (false)
#endif
