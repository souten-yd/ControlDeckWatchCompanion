# ControlDeck Watch Companion

M5Stack StopWatch（ESP32-S3・丸い 466×466 の AMOLED・タッチ・A/B ボタン・振動・マイクとスピーカー）を、ControlDeck の AI アシスタントの持ち歩き用の端末にするファームウェア。

ControlDeck 本体（サーバー側の口 `/api/v1/companion/device/*`）は [souten-yd/ControlDeck](https://github.com/souten-yd/ControlDeck) の `backend/app/companion/`。このリポジトリは機器の側だけを持つ（2026-12-05 に ControlDeck の `devices/m5-stopwatch` から履歴ごと移した）。

## できること

- 押して話す（A・長押し）→ ControlDeck の AI アシスタントが答えて読み上げる。アシスタントと同じ道具（Web 検索・ナレッジ・Noesis など）を使う。承認の要る操作は「はい／いいえ」で確かめる
- 長い仕事は「受け付けました」で返し、終わったら振動と「結果があります」で知らせる
- ニュース（待ち受けで左スワイプ）・知識の地図（右スワイプ）。Noesis から ControlDeck 経由で読む
- 設定アプリ（A+B を 1 秒押し続ける）: 情報・更新・明るさ・音量・暗くなるまで・Wi-Fi・ペアリング・診断・再起動
- Wi-Fi での更新（OTA。sha256 で確かめ、起動して 60 秒落ちなければ確定、落ちたら元の版へ戻る）
- 診断（電池・Wi-Fi・メモリ・失敗の記録）を ControlDeck へ送る。画面の写しも送れる

## ビルドと書き込み

```sh
pio run                 # ビルド（.pio/build/m5-stopwatch/firmware.bin）
pio run -t upload       # USB で書き込み（/dev/ttyACM0）
```

版は `platformio.ini` の `FW_VERSION`。Wi-Fi で配るときは ControlDeck の `app.companion.firmware.publish(版, bin)` で登録する（機器が状態を伝えるときに取り込む）。

## 元に戻す

出荷時の 16MB の写しは ControlDeck の `data/backups/m5-stopwatch-20261205/`（`restore.sh` と `SHA256SUMS`。リポジトリには入れていない）。

## 文書

- `docs/design.md`: 機器とサーバーの約束（API・画面・承認・OTA・診断）
