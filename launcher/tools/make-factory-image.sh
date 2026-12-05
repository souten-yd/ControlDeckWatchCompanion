#!/bin/bash
# 出荷後 1 回の USB 書き込み用の 1 つの画像（16MB）を作る。書き込みはしない。
# 使い方:
#   PYTHON=<platformio の python> bash tools/make-factory-image.sh [-b ランチャーのビルド先] [-a ota_0=companion.bin] [-a ota_1=chaoswatch.bin] [-n nvs.bin] [-o 出力]
# 中身: 0x0 bootloader / 0x8000 区画表 / 0x20000 ランチャー（factory）。-a で ota_0〜3 にアプリ、-n で NVS（0x9000・最大 64KB）を重ねる。
# otadata（0x19000）は空のまま → 起動はランチャー。アプリは最初の起動の launcher::begin() で台帳に名乗る（begin 未対応のアプリは「不明のアプリ」）。
# 区画の場所は partitions/launcher_16MB.csv と同じにすること（下の表）。
set -euo pipefail
B=".pio/build/launcher"; OUT="out/launcher-factory-16MB.bin"; NVS=""; APPS=()
while getopts "b:a:n:o:" o; do
  case $o in b) B="$OPTARG";; a) APPS+=("$OPTARG");; n) NVS="$OPTARG";; o) OUT="$OPTARG";; *) exit 2;; esac
done
declare -A OFF=([ota_0]=0x2E0000 [ota_1]=0x5E0000 [ota_2]=0x8E0000 [ota_3]=0xBE0000)
ARGS=(0x0 "$B/bootloader.bin" 0x8000 "$B/partitions.bin" 0x20000 "$B/firmware.bin")
if [ -n "$NVS" ]; then
  [ "$(stat -c %s "$NVS")" -le 65536 ] || { echo "nvs が 64KB を超えます" >&2; exit 1; }
  ARGS+=(0x9000 "$NVS")
fi
for a in "${APPS[@]}"; do
  slot="${a%%=*}"; file="${a#*=}"
  [ -n "${OFF[$slot]:-}" ] || { echo "不明の面: $slot" >&2; exit 1; }
  [ "$(stat -c %s "$file")" -le 3145728 ] || { echo "$file が 3MB を超えます" >&2; exit 1; }
  ARGS+=("${OFF[$slot]}" "$file")
done
mkdir -p "$(dirname "$OUT")"
"${PYTHON:-python3}" ~/.platformio/packages/tool-esptoolpy/esptool.py --chip esp32s3 merge_bin -o "$OUT" \
  --flash_mode dio --flash_size 16MB --fill-flash-size 16MB "${ARGS[@]}"
sha256sum "$OUT"
