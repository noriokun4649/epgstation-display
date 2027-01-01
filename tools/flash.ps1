# ビルドと、USBまたはWi-Fi経由の書き込み。Arduino IDE同梱のarduino-cliを使用
# ボードの設定とライブラリの版は、sketch.yamlのプロファイルに固定。足りないものは自動で取得
#   tools\flash.ps1              ビルドと書き込み (USBがなく、登録済みならWi-Fi)
#   tools\flash.ps1 -Wifi        Wi-Fi経由で書き込み
#   tools\flash.ps1 -Pair        Wi-Fi用の鍵を登録 (USB接続が必要。最初の1回だけ)
#   tools\flash.ps1 -BuildOnly   ビルドのみ
#   tools\flash.ps1 -DebugLog    開発用のログを出力するビルド
#   tools\flash.ps1 -Port COM5   ポートの指定
#   tools\flash.ps1 -Board xiao  Seeed XIAO 1.47インチ タッチディスプレイ用 (既定は waveshare)
param(
  [ValidateSet('waveshare', 'xiao')][string]$Board = 'waveshare',
  [string]$Port = '',
  [switch]$BuildOnly,
  [switch]$Wifi,
  [switch]$DebugLog,
  [switch]$Pair
)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

# ESP32-S3内蔵USBの識別番号
$EspVid = '0x303A'
$EspPid = '0x1001'
# 通信の速度と待ち時間
$BaudRate = 115200
$PairTimeoutSec = 40
$PairIntervalMs = 1000
$InfoTimeoutSec = 5
$ConnectTimeoutSec = 5
$UploadTimeoutSec = 180
$RestartTimeoutSec = 90
$RestartIntervalSec = 2
$Suffix = ''
if ($Board -eq 'xiao') { $Suffix = '-xiao' }
$Sketch = Join-Path (Split-Path $PSScriptRoot -Parent) 'epgstation_front_display'
# 差分ビルドが効くよう、短縮表記になり得るTEMPは不使用
$BuildDir = Join-Path $env:LOCALAPPDATA "Temp\epgstation-display-build$Suffix"
$BuildOptions = @()
if ($DebugLog) {
  $BuildDir += '-log'
  $BuildOptions = @('--build-property', 'compiler.cpp.extra_flags=-DDEBUG_LOG')
}

function Find-ArduinoCli {
  $command = Get-Command arduino-cli -ErrorAction SilentlyContinue
  if ($command) { return $command.Source }
  $relative = 'Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
  foreach ($root in @((Join-Path $env:LOCALAPPDATA 'Programs'), $env:ProgramFiles)) {
    $path = Join-Path $root $relative
    if (Test-Path $path) { return $path }
  }
  throw 'arduino-cliが見つかりません。Arduino IDE 2系を入れてください'
}

$PairFile = Join-Path $PSScriptRoot "ota$Suffix.local.json"
$OtaHost = 'epgstation-display.local'
$Curl = Join-Path $env:SystemRoot 'System32\curl.exe'

# USBのシリアルで鍵を受け取り、Windowsの利用者だけが読める形で保存
function Register-Key([string]$SerialPort) {
  $serial = New-Object System.IO.Ports.SerialPort $SerialPort, $BaudRate
  $serial.DtrEnable = $true
  $text = ''
  try {
    $serial.Open()
    $end = (Get-Date).AddSeconds($PairTimeoutSec)
    while ((Get-Date) -lt $end) {
      $serial.Write("ota-pair`n")
      Start-Sleep -Milliseconds $PairIntervalMs
      $text += $serial.ReadExisting()
      if ($text -match '\[ota\] pair ([0-9.]+) ([0-9a-f]{32})\r?\n') {
        $secure = ConvertTo-SecureString $Matches[2] -AsPlainText -Force
        @{ address = $Matches[1]; key = (ConvertFrom-SecureString $secure) } | ConvertTo-Json |
          Set-Content $PairFile -Encoding UTF8
        Write-Host "登録完了 ($($Matches[1]))"
        return
      }
    }
  } finally { $serial.Close() }
  throw '鍵を受け取れません。本体のWi-Fi接続と、設定の「Wi-Fi経由のアップデートを許可する」を確認してください'
}

function Get-DeviceInfo([string]$Address) {
  $json = & $Curl --silent --noproxy '*' --max-time $InfoTimeoutSec "http://$Address/info" | Out-String
  if ($LASTEXITCODE -ne 0) { return $null }
  try { $info = $json | ConvertFrom-Json } catch { return $null }
  if ($info.app -ne 'epgstation-display') { return $null }
  # 別のボード用の書き込みを防止
  if ($info.board -ne $Board) { return $null }
  return $info
}

function ConvertTo-Hex([byte[]]$Bytes) {
  return ([BitConverter]::ToString($Bytes) -replace '-', '').ToLower()
}

function Send-Firmware([string]$Bin) {
  if (-not (Test-Path $PairFile)) { throw '鍵が未登録です。USBでつないで -Pair を実行してください' }
  $pairing = Get-Content $PairFile -Raw -Encoding UTF8 | ConvertFrom-Json
  $secure = ConvertTo-SecureString $pairing.key
  $key = (New-Object System.Net.NetworkCredential('', $secure)).Password

  # IPアドレスが変わった場合は名前で検索
  $address = $null
  foreach ($candidate in @($pairing.address, $OtaHost)) {
    $info = Get-DeviceInfo $candidate
    if ($info) { $address = $candidate; break }
  }
  if (-not $address) { throw "本体 ($Board) が見つかりません。電源とWi-Fi、-Boardの指定を確認してください" }

  # 版の識別値: アプリ情報の中のELFのSHA-256
  $versionOffset = 0xB0
  $versionSize = 32
  $bytes = [IO.File]::ReadAllBytes($Bin)
  $version = ConvertTo-Hex $bytes[$versionOffset..($versionOffset + $versionSize - 1)]
  $digest = (Get-FileHash $Bin -Algorithm SHA256).Hash.ToLower()
  $hmac = New-Object System.Security.Cryptography.HMACSHA256 (, [Text.Encoding]::ASCII.GetBytes($key))
  $auth = ConvertTo-Hex $hmac.ComputeHash([Text.Encoding]::ASCII.GetBytes($info.nonce + $digest))

  $before = $info.label
  $stay = " (本体は $before のまま)"
  Write-Host "書き込み中... (Wi-Fi $address)"
  $reply = & $Curl --silent --show-error --noproxy '*' --connect-timeout $ConnectTimeoutSec --max-time $UploadTimeoutSec `
    -H 'Expect:' -H 'Content-Type: application/octet-stream' -H "X-Digest: $digest" -H "X-Auth: $auth" `
    --data-binary "@$Bin" "http://$address/update" | Out-String
  if ($LASTEXITCODE -ne 0) { throw "送信に失敗しました$stay" }
  if ($reply.Trim() -ne 'OK') { throw "本体が拒否しました: $($reply.Trim())$stay" }

  Write-Host '再起動を待っています...'
  $end = (Get-Date).AddSeconds($RestartTimeoutSec)
  while ((Get-Date) -lt $end) {
    Start-Sleep -Seconds $RestartIntervalSec
    $info = Get-DeviceInfo $address
    if ($info -and $info.version -eq $version -and $info.confirmed) {
      Write-Host "書き込み完了: $before → $($info.label)"
      return
    }
  }
  if ($info -and $info.version -ne $version) { throw "新しい版が起動せず、前の版に戻りました$stay" }
  throw '新しい版の起動を確認できません'
}

function Find-Port([string]$Cli) {
  $json = & $Cli board list --json | Out-String
  if ($LASTEXITCODE -ne 0) { throw 'ポートの一覧を取得できません' }
  $ports = @(($json | ConvertFrom-Json).detected_ports | ForEach-Object { $_.port } |
    Where-Object { $_.properties.vid -eq $EspVid -and $_.properties.pid -eq $EspPid } |
    ForEach-Object { $_.address })
  if ($ports.Count -eq 0) { throw '基板が見つかりません。USBの接続を確認してください' }
  if ($ports.Count -gt 1) { throw "ESP32が複数あります ($($ports -join ', '))。-Portで指定してください" }
  return $ports[0]
}

try {
  $cli = Find-ArduinoCli
  # 接続の問題はビルド前に検出
  if ($Pair) {
    if (-not $Port) { $Port = Find-Port $cli }
    Register-Key $Port
    exit 0
  }
  if (-not $BuildOnly -and -not $Wifi -and -not $Port) {
    try { $Port = Find-Port $cli } catch {
      if (-not (Test-Path $PairFile)) { throw }
      Write-Host "$($_.Exception.Message) → Wi-Fi経由に切り替えます"
      $Wifi = $true
    }
  }

  Write-Host 'ビルド中...'
  & $cli compile --profile $Board @BuildOptions --build-path $BuildDir $Sketch
  if ($LASTEXITCODE -ne 0) { throw 'ビルドに失敗しました' }
  if ($BuildOnly) { exit 0 }

  if ($Wifi) {
    Send-Firmware (Join-Path $BuildDir 'epgstation_front_display.ino.bin')
    exit 0
  }
  Write-Host "書き込み中... ($Port)"
  & $cli upload --profile $Board --port $Port --input-dir $BuildDir $Sketch
  if ($LASTEXITCODE -ne 0) { throw '書き込みに失敗しました。シリアルモニターを閉じてから試してください' }
  Write-Host '書き込み完了'
} catch {
  Write-Host "エラー: $($_.Exception.Message)" -ForegroundColor Red
  exit 1
}
