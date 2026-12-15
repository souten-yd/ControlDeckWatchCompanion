# ControlDeck Watch Companion

M5Stack StopWatch（466×466、A/B ボタンと振動）と M5Stack CoreS3（320×240、タッチと電源ボタン）を、ControlDeck の AI アシスタントの持ち歩き用の端末にするファームウェア。

ControlDeck 本体（サーバー側の口 `/api/v1/companion/device/*`）は [souten-yd/ControlDeck](https://github.com/souten-yd/ControlDeck) の `backend/app/companion/`。このリポジトリは機器の側だけを持つ（2026-12-05 に ControlDeck の `devices/m5-stopwatch` から履歴ごと移した）。

## できること

- 押して話す（StopWatch の A、または画面の長押し）→ ControlDeck の AI アシスタントが答えて読み上げる。アシスタントと同じ道具（Web 検索・ナレッジ・Noesis など）を使う。承認の要る操作は「はい／いいえ」で確かめる
- 設定の先頭にある **会話モードを始める** は、話し出しと短い無音を機器側で検出して、返事と読み上げの後にまた聞きます。字幕は出さず、相棒の動きで聞く・考える・話すを表示します。マイクを開いている間だけ画面上部にマイク印が出ます。下の停止ボタン、StopWatch の B、CoreS3 の電源短押し、または約30秒話さないと終了します。承認が必要な場合は通常の確認画面へ戻ります。停止より前に送信した処理はサーバー側で完了する場合があります。
- 長い仕事は「受け付けました」で返し、終わったら振動と「結果があります」で知らせる
- ニュース（待ち受けで左スワイプ）・知識の地図（右スワイプ）。Noesis から ControlDeck 経由で読む
- 設定（StopWatch は A+B を 0.8 秒、CoreS3 は電源の短押し）: 見た目・情報・明るさ・音量・暗くなるまで・使う LLM・読み上げの声と速さ・診断・画面の写し・登録のしかた・ホームへ戻る
- 診断（電池・Wi-Fi・メモリ・失敗の記録）を ControlDeck へ送る。画面の写しも送れる

## 動かし方（M5OS の ELF アプリ）

機器は M5OS（[souten-yd/M5BootLoader](https://github.com/souten-yd/M5BootLoader)）で動き、コンパニオンはその上の ELF アプリ（0.6.0〜）。

- **Wi-Fi・ControlDeck の住所・鍵は OS が持つ**。登録は OS のホームで、ControlDeck の 設定 › アカウント › コンパニオン機器 ›「USB でつないで登録」。アプリは読むだけで、自分のアクセスポイント・設定ページは持たない。未登録で起動すると登録の案内が出る。
- アプリ自身には OTA 機能がありません。配布には M5OS 用目録（`kind=m5os`）に対応した OS とサーバーが必要です。

## ビルド

```sh
# ELF（機器へ入れる物）。M5BootLoader の checkout で。OS のライブラリに無い記号があれば止まる
tools/build_apps.sh companion <この checkout> stopwatch <出力先>
tools/build_apps.sh companion <この checkout> cores3 <出力先>
# 配置は M5BootLoader AGENTS.md 2章を確認した上で、機器と同じ機種の ELF を選ぶ。
# CoreS3: 対応 M5OS の SD を使う。既存設定とアプリは上書きしない。
# StopWatch: 本体ストレージへ入れない。無保存起動が実機で検証されるまでは起動しない。

# 本体の版（同じソースのふつうの像。溢れとビルドの確認用。`pio run -t upload` はしない）
pio run -e m5-stopwatch-launcher -e m5-cores3-launcher

# PC の試験（設定の持ち方・Wi-Fi の理由の言葉）
g++ -std=c++17 -Wall -Itools/host/fake -Isrc -Ishim tools/host/test_wifi.cpp -o /tmp/t && /tmp/t
```

CoreS3 は共通画面を縦横比そのままで中央へ縮小します（描画とタッチで同じ座標変換を使用）。振動は StopWatch のみです。発話中のノイズ検出は端末内で動き、無音の待機データは送信しません。読み上げは ControlDeck 側が選んだ TTS の出力を生 PCM（モノラル 24 kHz）で受けるため、対応する ControlDeck では彩りCPUも同じ操作で使えます。

版は `platformio.ini` の `FW_VERSION`。shim（`shim/`）の正本は M5BootLoader の `shim/` で、まるごと写す（ここでは直さない）。試しの命令（USB シリアル）は `docs/design.md` 18.6。

## ControlDeck の目録用のローカル準備

対応版の M5BootLoader で作った機種別 ELF を、公開せずに検査・まとめる例:

```sh
python3 tools/package_m5os.py --version 0.6.0 --elf-dir <ELF の出力先> --out <空の新しい出力先>
```

公開用は `manifest.json` と機種別 ELF 2 本だけです。レガシーの `.bin`、工場用イメージ、Actions のビルド出力は添えません。タグでは公開されません。
手順と確認条件は [M5OS Release の手順](docs/release-m5os.md) を参照してください。

ControlDeck の M5OS 用目録に対応する構成では CoreS3 の SD 保存から起動できます。
StopWatch 向け ELF の公開は、設定やアプリを内蔵ストレージへ書かずに起動できる保証ではありません。
Wi-Fi で取得した ELF を RAM だけで起動する経路は別の検証が必要です。StopWatch でインストールや本体更新は行わないでください。

## 元に戻す

出荷時の 16MB の写しは ControlDeck の `data/backups/m5-stopwatch-20261205/`（`restore.sh` と `SHA256SUMS`。リポジトリには入れていない）。

## 文書

- `docs/design.md`: 機器とサーバーの約束（API・画面・承認・診断）。今の形（M5OS の ELF アプリ）は 18 章
