# ControlDeck Watch Companion

M5Stack StopWatch（ESP32-S3・丸い 466×466 の AMOLED・タッチ・A/B ボタン・振動・マイクとスピーカー）を、ControlDeck の AI アシスタントの持ち歩き用の端末にするファームウェア。

ControlDeck 本体（サーバー側の口 `/api/v1/companion/device/*`）は [souten-yd/ControlDeck](https://github.com/souten-yd/ControlDeck) の `backend/app/companion/`。このリポジトリは機器の側だけを持つ（2026-12-05 に ControlDeck の `devices/m5-stopwatch` から履歴ごと移した）。

## できること

- 押して話す（A・長押し）→ ControlDeck の AI アシスタントが答えて読み上げる。アシスタントと同じ道具（Web 検索・ナレッジ・Noesis など）を使う。承認の要る操作は「はい／いいえ」で確かめる
- 長い仕事は「受け付けました」で返し、終わったら振動と「結果があります」で知らせる
- ニュース（待ち受けで左スワイプ）・知識の地図（右スワイプ）。Noesis から ControlDeck 経由で読む
- 設定（A+B を 0.8 秒押し続ける）: 見た目・情報・明るさ・音量・暗くなるまで・使う LLM・読み上げの声と速さ・診断・画面の写し・登録のしかた・ホームへ戻る
- 診断（電池・Wi-Fi・メモリ・失敗の記録）を ControlDeck へ送る。画面の写しも送れる

## 動かし方（M5OS の ELF アプリ）

機器は M5OS（[souten-yd/M5BootLoader](https://github.com/souten-yd/M5BootLoader)）で動き、コンパニオンはその上の ELF アプリ（0.6.0〜）。

- **Wi-Fi・ControlDeck の住所・鍵は OS が持つ**。登録は OS のホームで、ControlDeck の 設定 › アカウント › コンパニオン機器 ›「USB でつないで登録」。アプリは読むだけで、自分のアクセスポイント・設定ページは持たない。未登録で起動すると登録の案内が出る。
- **更新は OS の目録から**（自分の OTA は持たない）。

## ビルド

```sh
# ELF（機器へ入れる物）。M5BootLoader の checkout で。OS のライブラリに無い記号があれば止まる
tools/build_apps.sh companion <この checkout> stopwatch <出力先>
tools/sdctl.py --port <口> push-elf companion <出力先>/companion-stopwatch.elf --name コンパニオン --version 0.6.0 --no-save-sync

# 本体の版（同じソースのふつうの像。溢れとビルドの確認用。`pio run -t upload` はしない）
pio run -e m5-stopwatch-launcher

# PC の試験（設定の持ち方・Wi-Fi の理由の言葉）
g++ -std=c++17 -Wall -Itools/host/fake -Isrc -Ishim tools/host/test_wifi.cpp -o /tmp/t && /tmp/t
```

版は `platformio.ini` の `FW_VERSION`。shim（`shim/`）の正本は M5BootLoader の `shim/` で、まるごと写す（ここでは直さない）。試しの命令（USB シリアル）は `docs/design.md` 18.6。

## 元に戻す

出荷時の 16MB の写しは ControlDeck の `data/backups/m5-stopwatch-20261205/`（`restore.sh` と `SHA256SUMS`。リポジトリには入れていない）。

## 文書

- `docs/design.md`: 機器とサーバーの約束（API・画面・承認・診断）。今の形（M5OS の ELF アプリ）は 18 章
