// EPGStation フロントディスプレイ
// 対応ボード: Waveshare ESP32-S3-Touch-LCD-1.47 / Seeed XIAO 1.47インチ タッチディスプレイ (ESP32-S3 Plus)
//
// 1. ライブラリマネージャで LovyanGFX と ArduinoJson (7系) を導入
// 2. ツールメニューを次のように設定して書き込み (esp32 ボードパッケージ 3.x)
// 3. 本体に出るQRコードをスマホで読み、Wi-Fiとサーバーを設定 (コードの書き換えは不要)
//
//    ボード           : ESP32S3 Dev Module (Seeedは XIAO_ESP32S3_PLUS)
//    USB CDC On Boot  : Enabled
//    Flash Size       : 16MB (128Mb)
//    Partition Scheme : 16M Flash (3MB APP/9.9MB FATFS)
//    PSRAM            : OPI PSRAM
//
// 処理の本体は main.cpp (このファイルは説明のみ)
