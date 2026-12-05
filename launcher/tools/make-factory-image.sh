#!/bin/bash
# 出荷後 1 回の USB 書き込み用の 1 つの画像を作る（書き込みはしない）。
# 使い方: bash tools/make-factory-image.sh [ランチャーの .pio/build/launcher]  → out/launcher-factory-16MB.bin
# 中身: 0x0 bootloader / 0x8000 区画表 / 0x20000 ランチャー。otadata（0x19000）は空のまま → 起動はランチャー。
set -euo pipefail
# esptool は rich_click を要る。PlatformIO の python を使う: PYTHON=~/.platformio/penv/bin/python bash tools/make-factory-image.sh ...
B="${1:-.pio/build/launcher}"
mkdir -p out
"${PYTHON:-python3}" ~/.platformio/packages/tool-esptoolpy/esptool.py --chip esp32s3 merge_bin -o out/launcher-factory-16MB.bin \
  --flash_mode dio --flash_size 16MB --fill-flash-size 16MB \
  0x0 "$B/bootloader.bin" 0x8000 "$B/partitions.bin" 0x20000 "$B/firmware.bin"
sha256sum out/launcher-factory-16MB.bin
