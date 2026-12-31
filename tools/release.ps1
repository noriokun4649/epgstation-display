# インターネット上で配布するファイルの作成。通常はGitHub Actionsが実行
#   tools\release.ps1               全ボードをビルドし、署名付きの更新情報 (update.json) とともに出力
#   tools\release.ps1 -NewKey       署名用の鍵を作成 (最初の1回だけ)
#   tools\release.ps1 -RegisterKey  署名用の鍵をGitHubのSecretsに登録 (リポジトリの作成後に1回だけ)
# 版の番号は src/model/version.h の APP_VERSION
param(
  [switch]$NewKey,
  [switch]$RegisterKey,
  [string]$FirmwareDir = '',  # ビルド済みのファイル (ボード名.bin) の場所。空ならビルド
  [string]$OutputDir = '',
  [string]$Tag = '',          # 指定時は、版の番号との一致を確認
  [string]$Repository = ''    # 指定時は、本体が見に行くURLとの一致を確認
)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

$AppId = 'epgstation-display'
$Boards = [ordered]@{ waveshare = ''; xiao = '-xiao' }
$KeyBytes = 32
$HexPerByte = 2
$HexRadix = 16
$JsonDepth = 3
$PointPrefix = '04'  # 圧縮なしの公開鍵の印
$Model = Join-Path (Split-Path $PSScriptRoot -Parent) 'epgstation_front_display\src\model'
$PublicKeyFile = Join-Path $Model 'release_key.h'
$PrivateKeyFile = Join-Path $PSScriptRoot 'ota-release.local.json'
$SecretName = 'RELEASE_SIGNING_KEY'
$Utf8 = New-Object System.Text.UTF8Encoding $false

function ConvertTo-Hex([byte[]]$Bytes) {
  return ([BitConverter]::ToString($Bytes) -replace '-', '').ToLower()
}
function ConvertFrom-Hex([string]$Text) {
  $bytes = New-Object byte[] ($Text.Length / $HexPerByte)
  for ($i = 0; $i -lt $bytes.Length; $i++) {
    $bytes[$i] = [Convert]::ToByte($Text.Substring($i * $HexPerByte, $HexPerByte), $HexRadix)
  }
  return , $bytes
}

# 秘密鍵は、Windowsの利用者だけが読める形で保存
function New-SigningKey {
  if (Test-Path $PrivateKeyFile) { throw "鍵は作成済みです ($PrivateKeyFile)。作り直すと、配布済みの本体は新しい版を受け付けません" }
  $ecdsa = [System.Security.Cryptography.ECDsa]::Create([System.Security.Cryptography.ECCurve+NamedCurves]::nistP256)
  $key = $ecdsa.ExportParameters($true)
  $point = (ConvertTo-Hex $key.Q.X) + (ConvertTo-Hex $key.Q.Y)
  $secure = ConvertTo-SecureString (ConvertTo-Hex $key.D) -AsPlainText -Force
  @{ public = $point; private = (ConvertFrom-SecureString $secure) } | ConvertTo-Json | Set-Content $PrivateKeyFile -Encoding UTF8
  $header = @"
#pragma once
// 更新情報の署名を確認する公開鍵 (P-256)。tools/release.ps1 -NewKey で作成
constexpr const char* RELEASE_PUBLIC_KEY =
  "$PointPrefix$point";

"@
  [IO.File]::WriteAllText($PublicKeyFile, ($header -replace "`r`n", "`n"), $Utf8)
  Write-Host "作成完了: $PrivateKeyFile"
}

# GitHub Actionsでは環境変数、手元では保存したファイルから取得
function Get-PrivateKey {
  $private = [Environment]::GetEnvironmentVariable($SecretName)
  if (-not $private) {
    if (-not (Test-Path $PrivateKeyFile)) { throw "署名用の鍵がありません。手元では -NewKey、GitHubでは -RegisterKey で用意してください" }
    $saved = Get-Content $PrivateKeyFile -Raw -Encoding UTF8 | ConvertFrom-Json
    $private = (New-Object System.Net.NetworkCredential('', (ConvertTo-SecureString $saved.private))).Password
  }
  $private = $private.Trim()
  if ($private -notmatch "^[0-9a-f]{$($KeyBytes * $HexPerByte)}$") { throw '署名用の鍵の形式が正しくありません' }
  return $private
}

# 秘密鍵が空なら、確認専用の鍵
function New-Signer([string]$Private) {
  $digits = $KeyBytes * $HexPerByte
  $header = Get-Content $PublicKeyFile -Raw -Encoding UTF8
  if ($header -notmatch "`"$PointPrefix([0-9a-f]{$digits})([0-9a-f]{$digits})`"") { throw 'release_key.hから公開鍵を読み取れません' }
  $point = New-Object System.Security.Cryptography.ECPoint
  $point.X = ConvertFrom-Hex $Matches[1]
  $point.Y = ConvertFrom-Hex $Matches[2]
  $key = New-Object System.Security.Cryptography.ECParameters
  $key.Curve = [System.Security.Cryptography.ECCurve+NamedCurves]::nistP256
  $key.Q = $point
  if ($Private) { $key.D = ConvertFrom-Hex $Private }
  # 組み合わせの違う鍵は、ここで例外になる環境もあり
  try { return [System.Security.Cryptography.ECDsa]::Create($key) } catch { throw '署名用の鍵と、本体に入れた公開鍵が一致しません' }
}

function Register-Secret {
  if (-not (Get-Command gh -ErrorAction SilentlyContinue)) { throw 'GitHub CLI (gh) が見つかりません' }
  # 既定のUTF-8では、ghに渡す鍵の先頭にBOMが混入
  [Console]::InputEncoding = $Utf8
  Get-PrivateKey | gh secret set $SecretName
  if ($LASTEXITCODE -ne 0) { throw '登録に失敗しました。リポジトリの作成とghのログインを確認してください' }
}

# 全ボードのビルドと、FirmwareDirと同じ形での出力
function Build-Firmware([string]$Directory) {
  $null = New-Item -ItemType Directory -Force $Directory
  foreach ($board in $Boards.Keys) {
    & (Join-Path $PSScriptRoot 'flash.ps1') -Board $board -BuildOnly | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "ビルドに失敗しました ($board)" }
    $built = Join-Path $env:LOCALAPPDATA "Temp\epgstation-display-build$($Boards[$board])\epgstation_front_display.ino.bin"
    Copy-Item $built (Join-Path $Directory "$board.bin")
  }
}

try {
  if ($NewKey) { New-SigningKey; exit 0 }
  if ($RegisterKey) { Register-Secret; exit 0 }
  $signer = New-Signer (Get-PrivateKey)
  $verifier = New-Signer ''
  $source = Get-Content (Join-Path $Model 'version.h') -Raw -Encoding UTF8
  if ($source -notmatch 'APP_VERSION = "(\d+\.\d+\.\d+)"') { throw 'version.hから版の番号を読み取れません' }
  $version = $Matches[1]
  if ($Tag -and $Tag -ne "v$version") { throw "タグ ($Tag) と、version.hの番号 ($version) が違います" }
  $url = "https://github.com/$Repository/releases/latest/download/update.json"
  if ($Repository -and -not $source.Contains("`"$url`"")) { throw "version.hのDEFAULT_UPDATE_URLを $url にしてください" }

  if (-not $OutputDir) { $OutputDir = Join-Path $env:LOCALAPPDATA 'Temp\epgstation-display-release' }
  $OutputDir = (New-Item -ItemType Directory -Force $OutputDir).FullName
  if (-not $FirmwareDir) {
    $FirmwareDir = Join-Path $env:LOCALAPPDATA 'Temp\epgstation-display-firmware'
    Build-Firmware $FirmwareDir
  }
  $items = [ordered]@{}
  foreach ($board in $Boards.Keys) {
    $file = "$AppId-$board-$version.bin"
    $path = Join-Path $OutputDir $file
    Copy-Item (Join-Path $FirmwareDir "$board.bin") $path
    $size = (Get-Item $path).Length
    $digest = (Get-FileHash $path -Algorithm SHA256).Hash.ToLower()
    # 項目と順番は、本体の release::signedText() と共通
    $text = @($AppId, $board, $version, $size, $digest) -join "`n"
    $data = [Text.Encoding]::UTF8.GetBytes($text)
    $signature = $signer.SignData($data, [System.Security.Cryptography.HashAlgorithmName]::SHA256)
    if (-not $verifier.VerifyData($data, $signature, [System.Security.Cryptography.HashAlgorithmName]::SHA256)) {
      throw '署名用の鍵と、本体に入れた公開鍵が一致しません'
    }
    $items[$board] = [ordered]@{ file = $file; size = $size; sha256 = $digest; signature = (ConvertTo-Hex $signature) }
  }
  $json = [ordered]@{ version = $version; boards = $items } | ConvertTo-Json -Depth $JsonDepth
  [IO.File]::WriteAllText((Join-Path $OutputDir 'update.json'), $json, $Utf8)
  Write-Host "作成完了 (v$version): $OutputDir"
} catch {
  Write-Host "エラー: $($_.Exception.Message)" -ForegroundColor Red
  exit 1
}
