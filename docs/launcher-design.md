# StopWatch の「最小 BIOS」（ランチャー）の設計

状態: 2026-12-05 第 1 版。調査と設計、ビルドが通る試作まで。**時計への書き込み・USB を開く作業・ライブラリの取得は一切していない**（実機で未確認の事項は 11 章に列挙）。
依頼（2026-12-05 利用者）: 「ウォッチの最小 BIOS みたいな、インターネットに接続したり、USB から接続して書き換えたりするような機能のベースの機能をまず用意して、それに上物の ControlDeck のコンパニオンだったり、新しく開発した ChaosWatch というアプリを入れて、入れ替えたりできるようにならないか」

## 1. 結論

- **できる。** ESP32-S3 の標準の仕組み（factory 区画のランチャー＋ ota 区画のアプリ＋ otadata）だけで足りる。ブートローダーの改造は要らない。
- **推す案: 最小のランチャーを自作する（M5Unified ベース・約 1.3MB・試作はビルド済み）。** 既存の bmorcelli/Launcher（MIT）を fork する案は採らない（理由は 2 章）。
- 戻る操作の肝は **「1 回きりの起動」**: アプリは起動の最初に otadata を消し、以後のリセット・クラッシュ・電源の入れ直しは**必ずランチャーへ戻る**。電源キーの 1 クリック（公式の説明ではリセット）で戻れるので、アプリに新しい操作を足さなくてよい。
- USB の ROM 書き込みはランチャーがどうなっても常に使えるので、最悪でも「USB で全部書き直す」で戻せる。出荷時の写し（data/backups/m5-stopwatch-20261205）の `restore.sh` は区画表ごと戻すので、そのまま有効。

## 2. 既存のランチャーとの比較（再発明しないための確認）

| 候補 | 対応・ライセンス | アプリの入れ方 | 戻る方法・区画 | StopWatch へ足す手間 | 判定 |
|---|---|---|---|---|---|
| **bmorcelli/Launcher**（M5Launcher） | MIT。2.4k star・更新は 2026-12-03・79 機種 / 9 社。**StopWatch は一覧に無い**（M5 の一覧は Cardputer・StickC・Core2・CoreS3・Tab5・PaperS3・StickS3・DinMeter ほか）。Waveshare の AMOLED 時計（CO5300）は既にある | SD カード・LauncherHub のカタログ（作者の運営する外部サービス）・直 URL（お気に入り）・WebUI・シリアル | 起動の最初にランチャーの画面→何も押さなければアプリ。区画表を**動的に書き換える**（アプリの大きさに合わせて作成・縮小・削除）。ビルドは作者の**自前ビルドの Arduino ライブラリ**（`launcher_keyboot_esp32-arduino-libs`＝名前からブートローダーの手当てと推測。**中身は未確認**）を取得して使う | 板ごとに `platformio.ini`＋`interface.cpp`。だが画面は Arduino_GFX 系の自前ドライバ（M5GFX ではない）。StopWatch は **M5IOE1 で表示の電源を入れ、M5PM1 で電源を管理**する必要があり、M5Unified の初期化が事実上必須。ドライバ・電源・タッチの 3 点を新規に書く。SD が前提の機能が多く、時計には SD が無い | **採らない**（下の理由） |
| Bruce（pr3y/Bruce） | AGPL-3.0。ランチャーではなく**ランチャーに入れる側のアプリ**。StopWatch の port は別の個人リポジトリにある（ライセンス表示なし） | — | — | — | 対象外（上物の候補ではあるが今回は不要） |
| stopwatch-hub（wujin941005） | 一部 FNCL（非商用） | 1 つのイメージに複数アプリを同梱（M5 公式のデモの上） | 入れ替えではなく同梱 | — | 目的（別々に更新・入れ替え）に合わない |
| M5Burner / Easyloader（M5Stack 公式） | 配布物。PC で全体を書く | PC から USB。時計の上では動かない | 全体を上書き（ランチャーが消える旨の注意書きが M5Burner の一覧にある） | — | ランチャーの代わりにならない。ただし「USB での書き換え」の手段として併用 |
| **自作の最小** | こちらのコード（ControlDeck と同じ扱い） | ControlDeck の目録（LAN）・USB（esptool の merge 画像） | factory＋ ota×4。区画表は固定。アプリは otadata を消して「1 回きりの起動」 | 既存の 2 アプリが使っている **M5Unified 0.3.1 がそのまま使える**（画面・タッチ・ボタン・電源）。試作はビルド済み | **推す** |

採らない理由（Launcher の fork）:

1. **画面・電源の層が合わない。** StopWatch は M5Unified/M5GFX が持つ専用の初期化（M5IOE1・M5PM1・CO5300 の QSPI・タッチ 2 種）に依存する（ChaosWatch の docs/HARDWARE.md で確認済み）。Launcher はそれを使わない設計で、足す作業は「ほぼ新規の移植」になる。fork すると、更新（79 機種の変更）に追従する負担だけが残る。
2. **前提が違う。** SD カード・LauncherHub・動的な区画表の書き換えが中心。ControlDeck には自前の目録と配布があり（下の 7 章）、時計に SD は無い。使わない機能が大半で、区画表の書き換えは最小 BIOS の「壊れにくさ」と逆向き。
3. **取得物の信頼。** ビルドに第三者の事前ビルド済み Arduino ライブラリ（ブートローダー込みと推測）が要る。こちらはコンパニオンと同じ pioarduino 公式の版で固定したい。
4. **得るもの（何十機種の対応・SD の管理）は要らない。** 必要なのは「一覧→入れる→起動→戻る→Wi-Fi の共有」で、試作 1 本が約 250 行で通った。

Launcher から**借りる考え方**: 区画の読み取り（アプリの有無の確認）・インストール前の画像検査・「アプリの版を台帳で持つ」。コードは持ち込まない（MIT なので出典を書けば可能だが、依存が増える）。出典の URL は 12 章。

## 3. ESP32-S3 の仕組み（公式の決まり）

- 起動は ROM → 2 段目ブートローダー（0x0）→ 区画表（0x8000）→ **otadata（2 区画）を読んで起動する app を決める**。otadata が空（どちらも無効）なら **factory** を起動する（factory が無ければ ota_0）。
- アプリから起動先を決めるのは `esp_ota_set_boot_partition(部分)`（otadata に書く）。次の再起動で有効。
- 戻す: otadata を消す（`esp_partition_erase_range`）と、次の起動は factory。**これが「アプリから戻る」の本体**。
- ロールバック（`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`）は otadata の「確認待ち」の印で動く。今のコンパニオンは 60 秒で確定する形で使っている。ランチャー入りでは otadata を毎回消すので、**確認はランチャー側の台帳（NVS の `cdlaunch`）で行う**（5 章）。
- **ROM の USB 書き込みは常に使える**（ブートローダー・ランチャー・アプリのどれが壊れても）。StopWatch では「電源ボタンを緑の LED が点滅するまで押し続けて離す」で書き込みモード（公式の説明）。時計は USB 経由で esptool が自動で書き込みモードへ入れた実績がある（2026-12-05 の写し取り）。
- 区画表を変えるときは、Arduino の `pio run -t upload` を使わない。PlatformIO は `boot_app0.bin` を 0xe000 へ書く（今回の試作のビルドで確認: 全体の画像が 0xe000 に boot_app0、0x200000 に firmware を置く表になった）。新しい配置では 0xe000 が nvs の中なので**壊れる**。書き込みはこのリポジトリの `launcher/tools/make-factory-image.sh` の 1 枚の画像か、`esptool write_flash` を明示のオフセットで。
- 出典: ESP-IDF の OTA・パーティション表・ブートローダーの説明（12 章）。M5Stack 自身が公式の PlatformIO の中に `m5stack_partitions_16MB_factory_4_apps.csv`（factory＋ ota×4）を同梱している（ota 3MB ×4 ＋ factory ＋ spiffs）＝この形は実績がある。

## 4. 区画表（16MB・試作 `partitions/launcher_16MB.csv`）

| 名前 | 種類 | 場所 | 大きさ | 根拠 |
|---|---|---|---|---|
| nvs | data | 0x009000 | 64KB | 今は 20KB。Wi-Fi・鍵（共通）＋アプリごとの設定＋ランチャーの台帳。移行では今の 20KB をそのまま写せる（4 章末） |
| otadata | data | 0x019000 | 8KB | 起動先。空なら factory |
| launcher | app/factory | 0x020000 | 1.875MB | 試作の実測 1.26MB（Wi-Fi・HTTP・M5Unified 込み・TLS 追加前）。TLS・一覧の画面を足して 1.7MB 以内に収める。足りなければ ota を 1 本減らして広げる |
| ota_0〜ota_3 | app | 0x200000 から 3MB ずつ | 12MB | コンパニオン 2.5MB（0.4.x の実測 2,493,536 B）に余裕 20%。ChaosWatch は CI の実測 758,144 B。**アプリ 2 つ × A/B の 2 面**＝更新の失敗・電源断でも前の面が残る |
| storage | data/spiffs | 0xE00000 | 1.94MB | 予備（今の 2 アプリはどちらも SPIFFS を使わない。将来の共有データ・ランチャーのキャッシュ用） |
| coredump | data | 0xFF0000 | 64KB | 今と同じ場所（コンパニオンの診断が使う） |

- 3MB 超のアプリは入らない（コンパニオンは今 2.5MB。増える場合は 4 面→ 3 面にして 4MB へ）。M5 の出荷時のアプリは 4.4MB あり**入らない**（区画に入れるのではなく、写し取りから USB で戻す）。
- A/B の割り当て: ランチャーが「どの区画に誰がいるか」を NVS `cdlaunch` の `s0`〜`s3`（`id|版`）で持つ。新しい版は同じアプリの使っていない面へ入れる。3 つ目のアプリが来たら、使っていない面を共用する（面が足りなければ A/B をやめて上書き）。
- 移行で NVS の中身を残す: 今の時計の 0x9000〜0xE000（20KB）を読み出して、新しい画像の 0x9000 へそのまま写す（残りは 0xFF＝空のページ。NVS の形式は同じ）。時計から読むのは USB が要るので、移行の当日に行う。

## 5. 起動と戻る

```
電源 ─► ブートローダー ─► otadata が空 ─► launcher（factory）
                                         ├ 一覧から選ぶ ─► 台帳に「試行 n」を書く ─► esp_ota_set_boot_partition(ota_x) ─► 再起動
アプリ（ota_x）の setup() の最初: launcher::begin("id","版") ─► otadata を消す ─► 以後どう終わってもランチャーへ
アプリが 30 秒動いた: launcher::confirm() ─► 台帳の ok = 試行 n
```

- **戻る操作は新しく要らない**: 電源キーの 1 クリック（公式: 電源オン / リセット）・電池切れ・クラッシュ・ウォッチドッグ・OTA 後の再起動、すべて「ランチャーへ」。アプリの中から戻る場合は `launcher::back()`（otadata を消して再起動）。
- 欠点と対策: 時計を普通に使っている間の再起動（電源の入れ直し）でも**ランチャーが先に出る**。→ ランチャーは「前回のアプリを自動で起動」の設定（既定は 3 秒の表示→ 前回のアプリ。タッチで止める）を持つ。クラッシュしたアプリは自動で起動しない（台帳の試行と確認が合わないとき、止まって理由を出す）。
- 台帳による巻き戻し: `try`（試行の回数）と `ok`（アプリが確認した回数）が違う状態でランチャーが起動したら「前の起動は確認できませんでした」と出し、同じアプリの前の面で起動する選択肢を出す（自動では起動しない）。
- アプリが `begin()` を呼ぶ前にクラッシュすると otadata が残り、再起動で同じアプリが起動し続ける。窓は ブートローダー〜setup() の間だけ。ブートローダーの標準のロールバック（確認待ちの印）を併用して、確認が無ければ前の起動先へ戻る形で二重にする（`launcher::begin()` の前に確認待ちの印は付いている）。**最悪は USB（ROM）**。
- ボタンの長押しで戻る案は採らない（ChaosWatch は黄＋青で設定を使っているなど、アプリの操作と競合する）。電源キーのリセットで足りる。電源キーのリセットの挙動は**実機で未確認**（11 章）。

## 6. ランチャーの機能

| 機能 | 内容 | 試作 |
|---|---|---|
| アプリの一覧 | 4 面を読む（先頭 0xE9 とアプリ記述の検査）→ 台帳（NVS）の名前・版を出す。タッチ・A ボタンで選ぶ | 済（ビルドのみ） |
| 選んで起動 | 試行を台帳へ書く → `esp_ota_set_boot_partition` → 再起動 | 済（ビルドのみ） |
| Wi-Fi の設定（共通） | 機器のアクセスポイントのポータル（コンパニオンの `portal.cpp` と同じもの）で 1 回だけ設定。NVS 名前空間 `cdwifi`（`ssid`・`pass`）。今の `cdcomp` から 1 回取り込む | 読み出しだけ（取り込み含む） |
| 目録と入れる | ControlDeck の `GET /companion/device/apps`（7 章）を取り、更新のあるアプリを入れる。書き込み先は `esp_ota_begin(区画)` で指定（Arduino の `Update` は「次の面」を選べないため使わない）。書きながら sha256。合ったときだけ `esp_ota_end`。**起動先は変えない**（入れても勝手に切り替えない） | 入れる関数まで（ビルドのみ） |
| 待ち受け（時刻） | 6.1 の案 B: HH:MM・日付・電池。RTC を読むだけ。SNTP で合わせる | 未 |
| 診断 | 版・heap・psram・電池・リセット理由・直近の台帳（試行と確認）・Wi-Fi の状態。コンパニオンの診断の送り（8 章の仕組み）に載せる | 画面のみ |
| USB での書き換え | ランチャー自体は何もしなくてよい（ROM が常にある）。画面に「書き込みモード」の手順（電源ボタン長押し）と、**USB 接続中は自動でシリアルのコマンド（`wifi`・`slots`・`erase <面>`）を受ける**ようにする（任意） | 未 |
| 元に戻す | 面ごとの「前の版で起動」・面の削除（空にする）・台帳の消去。出荷時の戻しは USB（9 章） | 未 |
| ランチャー自身の更新 | factory は A/B を持たない。更新は **USB で書く**（頻度を低く保つ）。将来、自己更新をやるなら ota の空き面へ新しいランチャーを入れ、起動後に自分の factory へ書く 2 段（失敗すると factory が壊れる＝USB 必須）。**当面は USB のみ** | 設計のみ |

### 6.1 ランチャーの待ち受け（時計の画面）— 利用者の決定 2026-12-05 を受けた案の比較

決定: **コンパニオンのアプリは時計（ウォッチフェイス）の機能を持たない**。AI アシスタントと相棒（キャラクター）が主役。時計としての画面は、ランチャーで入れ替える他のアプリ（ChaosWatch など）と、ランチャー自身の待ち受けに任せる。
影響: 5 章のとおり、電源キーのリセット・電源の入れ直しは**必ずランチャーに戻る**ので、ランチャーの待ち受けが「何もしていないときに最初に見える画面」になる。コンパニオンの今の待ち受け（時刻・要対応・相棒）から時刻の部分を外すので、時刻を見る場所を決める必要がある。

| 案 | 内容 | 良い点 | 悪い点 |
|---|---|---|---|
| A 時刻なし | 一覧（カード 4 つ）だけ。数秒で消灯 | 最小・コードが増えない・電池に優しい | 時計を見るために毎回アプリを起動する。時計の用途が成り立たない |
| **B 最小の時刻（推す）** | 待ち受けに HH:MM と日付・電池だけ（単色・大きな数字）。RTC（RX8130）を読むだけで Wi-Fi は使わない。タッチ・A ボタンで一覧へ。数秒で暗く→消灯（今のコンパニオンと同じ明るさの段階） | 約 40 行・TLS も Wi-Fi も要らない。時計として最低限使える。ランチャーが小さいまま | 見た目は素っ気ない。時刻合わせの手段が要る（下） |
| C 時計の画面（ウォッチフェイス）を持つ | 複数の文字盤・アニメ・複数の表示 | 見栄え | ランチャーが大きくなる（最小の BIOS でなくなる）・factory は USB でしか更新できないので、見た目の更新が重い。**時計の凝った画面は ChaosWatch など「入れ替えるアプリ」の仕事** |

時刻合わせ（B の前提）: RX8130 は VBAT が 10µF のコンデンサで、電池が無いとすぐ時刻が消える（ChaosWatch の docs/HARDWARE.md）。→ ランチャーが Wi-Fi 接続時に SNTP（または ControlDeck の `/device/status` の時刻）で RTC を合わせる（1 日 1 回まで・Wi-Fi は使ったらすぐ切る）。タイムゾーンは `cdctl` の `tz`（分）で共有（コンパニオンが今 NVS `cdcomp` の `tz` に持つものをここへ寄せる）。RTC が無効（年が 2000 年台前半など）なら「--:--」と「時刻を合わせる」の表示。
消費電力: AMOLED は黒地に細い白文字なら消費が小さい。待ち受けの表示は 12 秒で暗く・45 秒で消灯（今のコンパニオンの既定と同じ）。消灯中も RTC は動く（タッチ・ボタンで復帰）。
自動起動（12 章 3）との関係: 「前回のアプリを自動で起動」の既定をやめて**待ち受けで止まる**のが B と自然に合う（時計としてはランチャーの待ち受け＝いつもの画面）。コンパニオンは一覧から選ぶか、待ち受けのタッチ 1 回で起動できる。
推す: **B**。C はやらない（ランチャーの責務を増やさない）。A は時計の用途を捨てる案で、利用者の決定（時計は他に任せる）と合うが、ランチャーが時計の代わりに最低限を担う B のほうが実用的。

画面は円形 466×466。ランチャーの UI は文字が主（大きなカード 4 つ・日本語フォントはコンパニオンと同じ `lgfxJapanGothicP`）。

## 7. アプリ側・ControlDeck 側に要る変更

### 7.1 アプリ側（共通）
1. 区画表: アプリ用に `launcher` の env を足し、`partitions/launcher_16MB.csv` を使う（アプリの単独の env は残す）。**アップロードはこの env から行わない**。
2. `launcher/shim/launcher_shim.h`（試作に同梱・約 50 行）を取り込み、`setup()` の最初で `launcher::begin("id", 版)`、30 秒動いたら `launcher::confirm()`。
3. 共通の設定の置き場（NVS の共通の名前空間・**1 回だけ設定**）:
   - `cdwifi`: `ssid`・`pass`（ランチャーが持ち主。アプリは読むだけ。ポータルで変えるのはランチャー）。
   - `cdctl`: `url`（ControlDeck の住所）・`key`（`cdk_…` 機器の鍵）・`name`。組み付け（6 桁）はランチャーかコンパニオンのどちらで行っても共有される。
   - アプリごとの設定は今の名前空間のまま（コンパニオン `cdcomp`・ChaosWatch `chaoswatch`）。

### 7.2 ControlDeck コンパニオン（0.4.x → 0.5）
- `store.h`: Wi-Fi・URL・鍵を `cdwifi`・`cdctl` から読む（無ければ今の `cdcomp` から読む＝0.4.x の時計の設定が残る）。保存は両方へ（ランチャーが無い単独のビルドでも動く）。ポータルの Wi-Fi 入力は「ランチャーで設定してください」の案内へ（ランチャー入りのとき）。
- **自分の OTA を持たない**（ランチャー入りのビルド）: `Update.begin` は `esp_ota_get_next_update_partition` で次の ota 面を選ぶため、4 面の表では**別のアプリの面を上書きしうる**。更新の確認は残し、実際の書き込みは「ランチャーへ戻って入れる」に変える（`launcher::back()`＋ NVS の「更新を頼む」の旗）。60 秒確定のロジックは `launcher::confirm()` に置き換える。
- **時計（ウォッチフェイス）の機能を持たない**（利用者の決定 2026-12-05）: 待ち受けの時刻の表示を外し、AI アシスタントと相棒（キャラクター）の画面を主にする。時刻は内部（録音の時刻・診断・`restoreClockFromRtc`）には残す。時計の画面はランチャーの待ち受け（6.1）と ChaosWatch などに任せる。
- 起動の最初に `launcher::begin("companion", FW_VERSION)`。配布は `firmware.bin`（アプリだけ・これまでと同じ）。

### 7.3 ChaosWatch（souten-yd/ChaosWatch・**読むだけ・変更は別 PR**）
読んで分かったこと: MIT・PlatformIO（pioarduino 55.03.313・`default_16MB.csv`・`qio_opi`・M5Unified/M5GFX 0.3.1）・NVS は名前空間 `chaoswatch` のキー `cfg` の 1 つだけ・**SPIFFS 不使用・Wi-Fi 不使用**・CI はファームを artifact として出すのみ（Release なし）・`firmware.bin` は 758,144 B。
要る変更:
1. `platformio.ini` に launcher 用 env（区画表を共通のものへ・`-DCW_LAUNCHER=1`）。
2. `src/main.cpp` の `setup()` 冒頭に `launcher::begin("chaoswatch", CW_VERSION)`、30 秒後に `confirm()`。ChaosWatch は音声（スピーカー・マイク）を使うので、**戻る前に音を止める**（`M5.Speaker.stop()`）を `launcher::back()` の前に入れる。
3. CI: タグで `firmware.bin` と `manifest.json`（`id`・`version`・`size`・`sha256`）を **GitHub Release の資産**として出す。ControlDeck がそれを取り込む（7.4）。
4. 戻る操作の追加は不要（電源キーのリセット）。設定画面の最下段に「ランチャーへ」を足すと分かりやすい（任意）。
5. 電池・ボタンの競合: なし（ChaosWatch は BtnPWR をほぼ使わない。`cfg.pmic_button = true` は維持）。

### 7.4 ControlDeck 側（`backend/app/companion/`）
- **今の `firmware.py` を一般化する**（再発明しない）。いまは `KIND = "m5-stopwatch"` の 1 本で、置き場は `data/companion/firmware/<kind>.bin`＋`.json`、上限 4MiB・下限 64KiB・版は `x.y.z`・古い版は拒否・管理者だけ・監査つき。ほぼそのまま `kind` を複数（`companion`・`chaoswatch`）にできる構造。
- 口の追加:
  - `GET /companion/device/apps`（機器の鍵）→ `{apps:[{id, name, version, size, sha256, min_launcher, url}]}`。`url` は `/companion/device/apps/{id}/bin`（機器の鍵・監査 `companion.firmware.download` を流用）。
  - 登録: 既存の `PUT /companion/firmware?version=` に `kind` を足す（互換: 省略は従来の `m5-stopwatch`）。
  - **GitHub Release の取り込み**: 管理者が「ChaosWatch の最新を取り込む」（`gh` 相当の取得はサーバー側。Release API の `digest` の sha256 と照合してから置く）。**時計は GitHub と直接話さない**（時計は LAN の ControlDeck だけ。TLS の証明書管理・リダイレクトを時計に持たせない）。
  - 今の `GET /device/status` の `firmware`（コンパニオン用）は、移行の間は残し、ランチャーが入ったあとはランチャーが `apps` を見る。
- 画面（Settings › アカウント › コンパニオン機器）: 機器ごとの「入っているアプリ（面・版）」と「更新する」。ランチャーが診断で送る。
- 試験: kind ごとの登録・不正な画像の拒否・古い版の拒否・機器の鍵での取得・他の kind へ触れない、を `test_companion.py` に足す（この PR では実装しない）。

## 8. 安全

| 項目 | 方針 |
|---|---|
| 完全性 | 大きさ・sha256 を書きながら照合し、合ったときだけ有効化（今のコンパニオンの OTA と同じ）。画像の先頭 0xE9・`esp_ota_end` の検査。**起動先は入れただけでは変えない** |
| 真正性（署名） | 段階的にする。**第 1 段（この PR の範囲）**: LAN の ControlDeck から機器の鍵（Bearer）で取る＝経路は利用者の管理下。sha256 は ControlDeck が配る。**第 2 段（推奨・決めてほしい）**: manifest を **Ed25519 で署名**（秘密鍵は ControlDeck の管理者側・公開鍵はランチャーに埋め込み。検証は monocypher 等の 1 ファイルの公開ドメインの実装）。ControlDeck や GitHub の資産が差し替えられても、鍵が無ければ入らない。HTTPS は証明書の固定（ピン留め）が未対応なので、署名のほうが効く。ESP の Secure Boot・フラッシュ暗号化は**使わない**（一度有効化すると戻せず、USB 書き直しが制限される。この用途では過剰） |
| 巻き戻し | A/B の 2 面＋台帳（5 章）。「前の版で起動」。壊れた版を配ったら、より新しい版番号で直した版を登録（今と同じ） |
| 電源断 | 空き面にだけ書く。進行中に切れても、いまの面とランチャーは無傷 |
| ランチャーの壊れ | factory は更新しない（USB のみ）。壊れたら ROM の USB（電源ボタン長押し）で書き直す。ランチャーを触るのは稀にする |
| 電池 | 入れる前に充電中か 50% 以上（今のコンパニオンと同じ）。20% 未満は拒否 |
| 秘密 | Wi-Fi・鍵は今と同じ平文 NVS（暗号化なし）。ランチャーは鍵を画面・ログへ出さない。ControlDeck の機器の鍵は取り消せる（今と同じ） |

## 9. 移行（今の時計 0.4.x → ランチャー入り。**USB を 1 回だけ**）

> この手順は実機で未実施。実施は司令塔（利用者の許可のもと）が行う。

1. **事前に写しを取る**: 今の時計の全体の写し（2026-12-05 11:42 のものがある。ランチャー入りへ移す直前にもう 1 回）と、NVS（0x9000〜0xE000）を読み出す。
2. 画像を作る: ランチャー（`launcher/`）をビルド → `make-factory-image.sh` で 16MB の 1 枚（0x0 ブートローダー・0x8000 区画表・0x20000 ランチャー）。**その上に** (a) 手順 1 で取った NVS を 0x9000 へ、(b) コンパニオン（launcher env でビルドしたもの）を 0x200000（ota_0）へ、(c) ChaosWatch を 0x500000（ota_1）へ重ねる。otadata（0x19000）は空のまま＝起動はランチャー。**注意: アプリの A/B は 2 面ずつなので、初回は ota_0・ota_1 にそれぞれ別のアプリを置き、入れ替えの更新で ota_2・ota_3 を使う**（A/B の組はランチャーの台帳が持つため、面の番号は問わない）。
3. `esptool write_flash 0 <画像>` を 1 回（書き込みモード: 電源ボタンを緑の LED が点滅するまで押す）→ `verify_flash`。
4. 起動 → ランチャーが「不明のアプリ」を 2 つ見せる → どちらかを起動 → アプリの `begin()` が名乗って台帳に載る。Wi-Fi・鍵は旧 `cdcomp` から引き継がれる。
5. 以降のアプリの更新は ControlDeck から（USB 不要）。**ランチャー自身の更新だけ USB**。
6. 失敗したら（起動しない・画面が出ない）: USB（ROM）で **`bash data/backups/m5-stopwatch-20261205/restore.sh`**。区画表ごと出荷時へ戻る（NVS・storage・coredump は動いた分だけ写しと違うが、元の挙動には影響しない。README に記載）。

## 10. 出荷時の写しでの戻し方

- 写し: `data/backups/m5-stopwatch-20261205/stopwatch-original-16MB.bin`（0x0〜0x1000000・sha256 は `SHA256SUMS`）。元の区画表は nvs 0x9000(16KB)・otadata 0xd000・phy_init 0xf000・ota_0 0x20000(4.9MB・中身は 4.39MB の M5 のデモ)・ota_1 0x510000(空)・storage 0xa00000(4MB)・coredump 0xe00000。**factory 区画は無い**（出荷時は ota_0 が既に動いている）。
- 戻し: `restore.sh`（sha256 を確かめてから全体を書き、照合する）。区画表も書き戻すので、ランチャー入りの配置から**完全に元の配置へ戻る**。ランチャー経由の戻しは作らない（M5 のデモは 3MB の面に入らないため。要るなら ota を 2 本・各 5MB の別の表を作る手もあるが、利用の見込みが薄く、今は採らない）。

## 11. 試作の状態と、実機で未確認の事項

試作（`launcher/`）:
- ビルド済み: `pio run -d launcher -e launcher-offline`（コンパニオンの `.pio/libdeps` を借りる＝取得なしの確認用。通常の `launcher` env は M5Unified 0.3.1 / M5GFX 0.3.1 / ArduinoJson 7.4.2 を取得する）。**ランチャーは 1,264,187 B（factory の 1.875MB に対し 65%）**・RAM 33.7KB。
- 16MB の 1 枚の画像の生成を確認（`launcher/tools/make-factory-image.sh`・書き込みはしていない）。区画表のデコード（`gen_esp32part.py`）で配置を確認。
- 中身: M5Unified の画面（カード 4 つ・診断）・4 面の検査と台帳の読み取り・起動（`esp_ota_set_boot_partition`）・`cdwifi`／`cdcomp` の読み取り・「前の起動が未確認」の検知・`installer.h`（`esp_ota_begin` で面を指定・sha256 照合）・`shim/launcher_shim.h`（アプリ用の `begin/confirm/back`）。
- 未実装: Wi-Fi のポータル・目録の取得と画面・入れる処理の配線・USB のシリアルコマンド・前の版で起動の画面・自動起動の設定。

実機でしか確かめられない事項（次の段階で確かめる）:
1. **電源キーの 1 クリックが本当にリセット（再起動）になるか**。公式の説明は「1 クリックで電源オン / リセット」。M5PM1 の動作で、電源が一度切れる場合も otadata は残るので結果は同じ（ランチャーへ戻る）。長押しの挙動は公式に記載なし。
2. otadata を消して再起動 → factory が起動すること（ESP-IDF の決まり通りのはずだが、StopWatch の Arduino 版ブートローダーで確認）。
3. 3MB の面を 0x800000 以降（ota_2・ota_3）に置いて起動できること（M5 公式の表と同じ形なので問題ない見込み）。
4. アプリが `M5.begin` の前に `launcher::begin` を呼んでも、PSRAM・フラッシュの書き込み（otadata の消去）が支障ないこと。消去は 8KB（2 セクタ）。毎回の起動で 1 回＝1 日数回で寿命の問題はない。
5. 移行後も `cdcomp` の Wi-Fi・鍵が読めること（NVS の 20KB を 64KB へ写す手順）。
6. ChaosWatch が 3MB の面から動くこと（アプリは表に依存しない。音・マイクは確認要）。

## 12. 決めてほしいこと

1. **自作の最小で進めてよいか**（Launcher の fork は採らない案）。
2. **署名の段階**: 第 1 段（sha256 のみ・LAN の ControlDeck）で始めて、第 2 段（Ed25519）を後で足すか、最初から入れるか。
3. **自動起動の既定**（3 秒後に前回のアプリ／常にランチャーの待ち受けで止まる。6.1 の B なら後者が自然）。
3b. **ランチャーの待ち受けに最小の時刻（6.1 の B）を置くか**。
4. **コンパニオンの OTA をランチャーへ移す**（コンパニオン自身の更新はやめる）でよいか。
5. ランチャー自身の更新は **当面 USB のみ**でよいか。
6. 次の PR の順: ① ランチャー（Wi-Fi・目録・入れる）② ControlDeck の `apps` の口（kind の一般化）③ コンパニオン・ChaosWatch の取り込み（別リポジトリなので別 PR）④ 移行（実機）。

## 13. 出典

- bmorcelli/Launcher（MIT・README・wiki「How Launcher works」「Functionalities explained」「Supported devices」「Obtaining binaries to launch」）: https://github.com/bmorcelli/Launcher ・ https://github.com/bmorcelli/Launcher/wiki
- Launcher のビルド設定（自前ビルドのライブラリ・区画表 `custom_16Mb.csv`）: https://github.com/bmorcelli/Launcher/blob/main/platformio.ini ・ https://github.com/bmorcelli/myLibBuilder
- Bruce（AGPL-3.0・Launcher と併用）: https://github.com/pr3y/Bruce
- M5Stack StopWatch の公式（ボタン・書き込みモード・PlatformIO の設定・電源ボタン）: https://docs.m5stack.com/en/core/StopWatch
- M5Stack の同梱の区画表（factory ＋ ota×4）: arduino-esp32 の `tools/partitions/m5stack_partitions_16MB_factory_4_apps.csv`（pioarduino 55.03.313 に同梱・手元で確認）
- ESP-IDF の OTA・パーティション表（otadata が空なら factory・`esp_ota_set_boot_partition`・ロールバック）: https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html ・ https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/partition-tables.html
- StopWatch 向けの他の事例（stopwatch-hub）: https://github.com/wujin941005/stopwatch-hub
- ChaosWatch: https://github.com/souten-yd/ChaosWatch （README・docs/HARDWARE.md・platformio.ini・.github/workflows/build.yml・NVS の使い方を `gh` で読んだ）
