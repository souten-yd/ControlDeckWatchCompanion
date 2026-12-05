# kizuna の素材（取り込み）

出どころ: https://github.com/souten-yd/kizuna （利用者の公開リポジトリ。読んで写しただけで、向こうは変えていない）。2026-12-06 に取得。

| ここ | kizuna 側の道 | 使い道 |
| --- | --- | --- |
| `variants/master.png` ほか | `assets/kizuna/variants/` | master（仕上げ）・blank_face（目口なし）・eye_closed/half/left/right・mouth_small/medium/wide。束の体・頭・目・口 |
| `variants/blank_face2.png` | 同上 | 使わない（RGB・背景が黒。写しだけ） |
| `front.png` | `assets/kizuna/base/front.png` | 使わない（参照） |
| `eye_anchor.json` | `assets/kizuna/eye_anchor.json` | 参照（束の位置合わせは自前で測る） |
| `sheets/emotion_micro.png`・`expression_sheet_v2.png` | `assets/source/` | 表情（聞く・考える・驚く・困る・喜ぶ・笑う）のセル |
| `sheets/eye_direction_set.png` | `assets/source/` | 参照のみ |

`variants/_incoming/` は下書き（中身は variants と同じ絵）なので写していない。束の作り方は `tools/build_kizuna_pack.py` と docs/design.md の 15 章。
