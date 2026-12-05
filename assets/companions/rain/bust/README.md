# レインのバストアップ

丸型の Watch Companion 向けの完成コマ10枚と交換用パーツ26枚。PNG はすべて 466 × 466 px の RGBA。完成コマは頭頂のアホ毛から肩の少し下までを収め、円の中心 `(233, 233)` から半径 217 px 以内に絵を配置している。直径 466 px の表示円に対し、縁に少なくとも 16 px の余白をとる。

## 完成コマ

| ファイル | 用途 |
| --- | --- |
| [01-idle.png](01-idle.png) | 待機。正面を向き、口を閉じてほほえむ。 |
| [02-blink.png](02-blink.png) | まばたき。待機姿勢のまま目を閉じる。 |
| [03-sleep.png](03-sleep.png) | 眠る。まぶたをゆるく閉じ、口をわずかに開ける。 |
| [04-listen.png](04-listen.png) | 聞く。肩の上に片手を上げて耳に添える。 |
| [05-think.png](05-think.png) | 考える。視線を上に向け、あごに片手を添える。 |
| [06-talk.png](06-talk.png) | 話す。口を小さく開く。 |
| [07-talk-2.png](07-talk-2.png) | 話す。口を横に広く開く。 |
| [08-happy.png](08-happy.png) | 喜ぶ。笑いながら両手を肩の近くに上げる。 |
| [09-troubled.png](09-troubled.png) | 困る。眉の内側を上げ、視線を少し外す。 |
| [10-notify.png](10-notify.png) | 知らせる。片手の人差し指を立てる。 |

## 交換用パーツ

| ファイル | 用途 |
| --- | --- |
| [body.png](parts/body.png) | 共通の首と肩。チョーカーとジャケットの襟を含む。 |
| [head-front.png](parts/head-front.png) | 正面の頭。 |
| [head-left.png](parts/head-left.png) | 画面左を向く頭。正面から約 20°。 |
| [head-right.png](parts/head-right.png) | 画面右を向く頭。正面から約 20°。 |
| [eyes-alert.png](parts/eyes-alert.png) | 見開いた目。通知など。 |
| [eyes-blink.png](parts/eyes-blink.png) | 一瞬目を閉じるまばたき。 |
| [eyes-happy.png](parts/eyes-happy.png) | 弧を描く、笑って閉じた目。 |
| [eyes-listen.png](parts/eyes-listen.png) | 相手に向けた注意深い視線。 |
| [eyes-neutral.png](parts/eyes-neutral.png) | 正面を向く通常の目。 |
| [eyes-sleep.png](parts/eyes-sleep.png) | 力を抜いて閉じた目。 |
| [eyes-think.png](parts/eyes-think.png) | 上に寄せた考え中の視線。 |
| [eyes-troubled.png](parts/eyes-troubled.png) | 目をやや細めた困り顔。 |
| [eyes-wink.png](parts/eyes-wink.png) | 画面右の目を閉じるウインク。 |
| [brows-cheerful.png](parts/brows-cheerful.png) | 喜んだときに上がる眉。 |
| [brows-curious.png](parts/brows-curious.png) | 片方を上げる好奇心の眉。 |
| [brows-neutral.png](parts/brows-neutral.png) | 通常の眉。 |
| [brows-worried.png](parts/brows-worried.png) | 内側を上げた困り顔の眉。 |
| [mouth-laugh.png](parts/mouth-laugh.png) | 大きく笑う口。 |
| [mouth-neutral.png](parts/mouth-neutral.png) | 閉じた通常の口。 |
| [mouth-notify.png](parts/mouth-notify.png) | 通知時の明るい開口。 |
| [mouth-sleep.png](parts/mouth-sleep.png) | 眠って少し開いた口。 |
| [mouth-smile.png](parts/mouth-smile.png) | 口を閉じたほほえみ。 |
| [mouth-talk-wide.png](parts/mouth-talk-wide.png) | 発話時の横に広い口。 |
| [mouth-talk.png](parts/mouth-talk.png) | 発話時の小さい開口。 |
| [mouth-think.png](parts/mouth-think.png) | 片端が下がる考え中の口。 |
| [mouth-worried.png](parts/mouth-worried.png) | 小さく波打つ困り顔の口。 |

## 重ね方と座標

原点は 466 × 466 キャンバスの左上 `(0, 0)`。x は右、y は下に増える。首の回転中心は、あごの下の首の中央 `(236, 322)`。左右の頭はあらかじめその首に合う位置に配置してある。

`body` → `head` → `eyes` → `brows` → `mouth` の順に、RGBA のアルファで重ねる。正面は部品をすべて `(0, 0)` に重ねるだけでよい。頭3枚はどれも目・眉・口を描き込んでいない。

左右を向く場合も `body` と `head` は `(0, 0)` で重ねる。目・眉・口は表の正面の座標を中心に指定サイズで切り出す。画面左・右の目と眉を個別に扱う。表の移動先に使う幅は「元幅 × 横倍率」を最も近い整数に丸めた値で、高さは元のまま。変形後の左上を `(移動先 x − 幅の整数半分, 移動先 y − 高さの整数半分)` として貼る。補間は Lanczos。

| 切り出し | サイズ（px） | 正面の中心 (x, y) | 左向きの中心・横倍率 | 右向きの中心・横倍率 |
| --- | --- | --- | --- | --- |
| 画面左の目 | 64 × 48 | (198, 251) | (163, 251) × 0.76 | (222, 253) × 0.96 |
| 画面右の目 | 64 × 48 | (281, 252) | (243, 253) × 0.94 | (302, 253) × 0.73 |
| 画面左の眉 | 40 × 24 | (211, 224) | (160, 231) × 0.72 | (237, 224) × 1.00 |
| 画面右の眉 | 40 × 24 | (309, 233) | (242, 224) × 1.10 | (313, 243) × 0.58 |
| 口 | 64 × 40 | (242, 291) | (198, 290) × 0.90 | (269, 290) × 0.90 |

## 参照画像と生成指示

組み込みの `image_gen` を使用し、各呼び出しで `transparent_background: true` を指定した。生成結果はアルファを保持したまま切り出し、背景のごく薄い孤立画素を除いて、共通キャンバスに縮小・配置した。

- `.refs/rain-reference.png` はキャラクター設定画。アホ毛、左側のオレンジのメッシュ、顔、ジャケットの襟、チョーカーの参照に使用した。
- `.refs/rain-full/` の各コマはローカルの `origin/assets/rain`（`9471fbc12e797abcc965c3c2a96711e6212dde04`）の全身版。全10コマを見比べ、各コマの表情やジェスチャーを対応させた。
- 下記の「引き継ぎ素材」は中断前に生成された画像。再開時に確認した素材を編集元とし、完成ファイルは以下の指示で出力した画像から作った。

| 引き継ぎ素材 | 生成 PNG |
| --- | --- |
| 待機バスト | `exec-f2c54890-25b4-4d5c-a549-07ece69a00c9.png` |
| 聞くバスト | `exec-8d516524-2949-4dc0-aa88-9234adc8d138.png` |
| 広く話すバスト | `exec-babee456-8c83-4c06-977a-f021b27d4f42.png` |
| 通知バスト | `exec-4aa121d9-90d6-45ff-96cb-3a76bb8dd8dc.png` |
| 正面の素の頭 | `exec-8c97994d-bd61-4f8d-bc1a-8280ad4a4b1c.png` |
| 開いた目 | `exec-f8a1f64b-1dba-4161-b183-33883db94bba.png` |
| 閉じた目 | `exec-c3c4823a-d5d1-4465-aa66-925ad49426d3.png` |
| まばたきの目 | `exec-09e520d1-1e27-4a6a-ab07-fe96c46853b6.png` |

<details>
<summary>完成コマ10枚の生成指示</summary>

### `01-idle.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-reference.png` → `.refs/rain-full/01-idle.png`。

```text
Use case: game-asset. Produce one transparent raster bust of Rain using image one as the locked master for the silhouette, framing, hairstyle, slate-gray eye model, colors, line weight, pose, and shape of the open black hoodie with orange lining around a plain white T-shirt and a black choker. Preserve the chocolate short tousled hair, large curved ahoge, bright orange lock on the viewer’s left, warm peach face, and polished anime cel shading. Image two is the design sheet and image three is the analogous full-body sprite. Rain faces the viewer with a small relaxed closed smile and hands out of the frame. Keep all apparent proportions and local detail of image one. Keep the entire ahoge, both shoulders and a gently curved crop slightly below the shoulders; center the character in the square with generous empty margin for a watch circle. Real transparent background. No text, labels, logos, ornaments, props, ground shadow, symbols or surrounding marks.
```

### `02-blink.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/02-blink.png`。

```text
Use case: game-asset. Edit image one, the locked Rain idle bust sprite, into one matching blink frame. Image two shows the analogous full-body pose for expression reference only. Preserve the first image's near-front camera, face scale, layout, hair silhouette and orange lock on viewer's left, line weight, warm peach skin, black choker, and open black jacket with orange hood lining framing a plain white shirt. Framing includes the whole ahoge, head, and shoulders, ending slightly below the shoulders with the reference's shallow arcing base. Only the eyes change: replace both visible irises with narrow natural relaxed curved upper eyelid lines for a quick blink. Preserve the exact idle closed-mouth smile, same head angle, hand-free silhouette, pose and frame. Keep the immediate character silhouette clean and suitable for a circular watch display. Single centered sprite, with generous blank margin and a genuine transparent background. No text, logos, lettering, symbols, props or shadow.
```

### `03-sleep.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/03-sleep.png`。

```text
Use case: game-asset. Edit image one, the locked Rain idle bust sprite, into one matching sleep frame. Image two shows the analogous full-body pose for expression reference only. Preserve the first image's near-front camera, face scale, layout, hair silhouette and orange lock on viewer's left, line weight, warm peach skin, black choker, and open black jacket with orange hood lining framing a plain white shirt. Framing includes the whole ahoge, head, and shoulders, ending slightly below the shoulders with the reference's shallow arcing base. Both hands stay outside the bust. Both eyes rest closed with two thin relaxed upper eyelid curves. Her head droops just subtly; the tiny mouth is slightly parted and peaceful. Keep the head placement close to the source. Keep the immediate character silhouette clean and suitable for a circular watch display. Single centered sprite, with generous blank margin and a genuine transparent background. No text, logos, lettering, symbols, props or shadow.
```

### `04-listen.png`

入力画像（指定順） 引き継ぎ素材の「聞くバスト」 → 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/04-listen.png`。

```text
Use case: game-asset. Produce one transparent raster bust of Rain using image one as the locked master for the silhouette, framing, hairstyle, slate-gray eye model, colors, line weight, pose, and shape of the open black hoodie with orange lining around a plain white T-shirt and a black choker. Preserve the chocolate short tousled hair, large curved ahoge, bright orange lock on the viewer’s left, warm peach face, and polished anime cel shading. Image two is the matching idle bust, image three is the full-body gesture. Keep a single open hand by the viewer-right ear coming naturally from one bent sleeve, at or above shoulder height, with an attentive gaze and closed mouth. Preserve the exact drawing of image one as much as possible. Keep the entire ahoge, both shoulders and a gently curved crop slightly below the shoulders; center the character in the square with generous empty margin for a watch circle. Real transparent background. No text, labels, logos, ornaments, props, ground shadow, symbols or surrounding marks.
```

### `05-think.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/05-think.png`。

```text
Use case: game-asset. Edit the first image, a locked bust sprite of Rain, into one matching thinking frame. The second image is the full-body thinking pose for expression and hand reference only. Preserve first image's straight-on face placement, large slate-gray eyes, chocolate-brown bob, prominent curved ahoge, bright orange lock on viewer's left, dark outline weight, peach skin shading, open black jacket with orange hood lining and piping, white undershirt and black choker. Keep the same framing from ahoge to slightly below shoulders and the gently curved cutout base. Give the eyes a small upward, sideways thinking gaze, a small closed thoughtful mouth, and have one bent jacket sleeve bring a single hand with knuckles resting lightly just under the chin. Keep the hand low enough to leave both eyes fully visible and near the middle so it fits within a round watch display. Draw only this single centered anime cel-shaded bust. Genuine transparent background, generous empty margin, no text, logos, letters, props, decorative marks, or shadow.
```

### `06-talk.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/06-talk.png`。

```text
Use case: game-asset. Edit image one, the locked Rain idle bust sprite, into one matching quiet speaking frame. Image two shows the analogous full-body pose for expression reference only. Preserve the first image's near-front camera, face scale, layout, hair silhouette and orange lock on viewer's left, line weight, warm peach skin, black choker, and open black jacket with orange hood lining framing a plain white shirt. Framing includes the whole ahoge, head, and shoulders, ending slightly below the shoulders with the reference's shallow arcing base. Keep slate-gray eyes and brows in the same positions and keep the hands out of frame. Give Rain a small open rounded speaking mouth, with a dark warm interior and a subtle muted pink tongue. The mouth is clearly smaller than an open grin. Keep the immediate character silhouette clean and suitable for a circular watch display. Single centered sprite, with generous blank margin and a genuine transparent background. No text, logos, lettering, symbols, props or shadow.
```

### `07-talk-2.png`

入力画像（指定順） 引き継ぎ素材の「広く話すバスト」 → 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/07-talk-2.png`。

```text
Use case: game-asset. Produce one transparent raster bust of Rain using image one as the locked master for the silhouette, framing, hairstyle, slate-gray eye model, colors, line weight, pose, and shape of the open black hoodie with orange lining around a plain white T-shirt and a black choker. Preserve the chocolate short tousled hair, large curved ahoge, bright orange lock on the viewer’s left, warm peach face, and polished anime cel shading. Image two is the matching idle bust, image three is the full-body expression. Rain looks ahead; open the mouth horizontally wide as an animated speaking vowel, with a deep warm interior and a peach tongue. Keep hands out of the frame. Preserve the exact drawing of image one as much as possible. Keep the entire ahoge, both shoulders and a gently curved crop slightly below the shoulders; center the character in the square with generous empty margin for a watch circle. Real transparent background. No text, labels, logos, ornaments, props, ground shadow, symbols or surrounding marks.
```

### `08-happy.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/08-happy.png`。

```text
Use case: game-asset. Edit image one, the locked Rain idle bust sprite, into one matching happy frame. Image two shows the analogous full-body pose for expression reference only. Preserve the first image's near-front camera, face scale, layout, hair silhouette and orange lock on viewer's left, line weight, warm peach skin, black choker, and open black jacket with orange hood lining framing a plain white shirt. Framing includes the whole ahoge, head, and shoulders, ending slightly below the shoulders with the reference's shallow arcing base. Closed smiling eyes, a visibly open joyful laugh, and two tiny delighted fists lifted near the shoulders, low and close to the body. Keep the same head placement and face scale. Keep the immediate character silhouette clean and suitable for a circular watch display. Single centered sprite, with generous blank margin and a genuine transparent background. No text, logos, lettering, symbols, props or shadow.
```

### `09-troubled.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/09-troubled.png`。

```text
Use case: game-asset. Edit image one, the locked Rain idle bust sprite, into one matching mildly troubled frame. Image two shows the analogous full-body pose for expression reference only. Preserve the first image's near-front camera, face scale, layout, hair silhouette and orange lock on viewer's left, line weight, warm peach skin, black choker, and open black jacket with orange hood lining framing a plain white shirt. Framing includes the whole ahoge, head, and shoulders, ending slightly below the shoulders with the reference's shallow arcing base. Rain glances slightly aside with both slate-gray eyes visible, inner ends of the brows raised with worry, and a little wavy closed frown. Keep hands out of frame and avoid sweat marks. Keep the immediate character silhouette clean and suitable for a circular watch display. Single centered sprite, with generous blank margin and a genuine transparent background. No text, logos, lettering, symbols, props or shadow.
```

### `10-notify.png`

入力画像（指定順） 引き継ぎ素材の「通知バスト」 → 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/10-notify.png`。

```text
Use case: game-asset. Produce one transparent raster bust of Rain using image one as the locked master for the silhouette, framing, hairstyle, slate-gray eye model, colors, line weight, pose, and shape of the open black hoodie with orange lining around a plain white T-shirt and a black choker. Preserve the chocolate short tousled hair, large curved ahoge, bright orange lock on the viewer’s left, warm peach face, and polished anime cel shading. Image two is the matching idle bust, image three is the full-body gesture. Rain raises one finger near the shoulder and looks forward with brightly alert eyes and an open announcing smile. Preserve the exact drawing of image one as much as possible. Keep the entire ahoge, both shoulders and a gently curved crop slightly below the shoulders; center the character in the square with generous empty margin for a watch circle. Real transparent background. No text, labels, logos, ornaments, props, ground shadow, symbols or surrounding marks.
```

</details>

<details>
<summary>交換用パーツ26枚の生成指示</summary>

### `parts/body.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/01-idle.png`。

```text
Use case: game-asset. Create one transparent layer containing just the existing neck and shoulders of the first supplied Rain bust, keeping their exact position and artwork. Image two confirms clothing design. Remove the entire head and all hair. Preserve the small peach neck, black choker with ring, same open black jacket with orange hood lining, white shirt, and the bust's smooth gently arcing bottom crop. The top of the small neck can extend to the line where the chin used to be; do not add a head or face. Keep the body facing straight ahead, level symmetric shoulders. Do not copy any other body sections from the full-body figure. Single disconnected-free cutout with real transparency, no hands, props, letters, marks or logos.
```

### `parts/head-front.png`

入力画像（指定順） 引き継ぎ素材の「正面の素の頭」 → 引き継ぎ素材の「待機バスト」 → `.refs/rain-reference.png`。

```text
Use case: game-asset. Keep the exact transparent head in image one, for a reusable head layer of Rain. Image two is the matching bust and image three the design sheet. Keep the complete curved ahoge, short dark chocolate cuts, orange face-framing lock on the viewer’s left, ears, warm shaded skin and blush, and the existing face outline. Front view, head upright. A small existing nose highlight is fine. The eye and mouth regions are unbroken shaded peach skin with no eyes, eyelashes, eyebrows or mouth. Include no neck, collar, shoulders, props, logos or text. Preserve the silhouette, composition and cel shading of image one as closely as possible. True transparent background.
```

### `parts/head-left.png`

入力画像（指定順） 引き継ぎ素材の「正面の素の頭」 → `.refs/rain-reference.png`。

```text
Use case: game-asset. Edit the first supplied image, the featureless transparent bust head of Rain, into a matching interchangeable head layer turned by about 20 degrees so the nose points toward the viewer’s left side of the image. Image two is the character design sheet for identity only. Rain has chocolate-brown tousled short hair, a prominent curved ahoge, orange streak on the viewer's left, a large round peach-toned face, crisp dark anime inks and clean cel shading. Preserve the reference's type of rendering, hair cuts, hair color and pattern, orange streak, ear design and cheek shading. A single cutout from complete ahoge to chin, including ears and all hair around the face. The head is a very slight three-quarter turn, with both cheek planes visible. Keep the head upright with no tilt. The forehead and the cheeks should be peach color, and the plane of the nose can be indicated with one subtle highlight. Keep the eye sockets and mouth area completely blank skin. No eyes, eyelashes, eyebrows, eye holes, mouth, neck, choker, clothes, marks, text, accessories or outline around the empty eye area. Single centered isolated square asset with a genuine transparent background.
```

### `parts/head-right.png`

入力画像（指定順） 引き継ぎ素材の「正面の素の頭」 → `.refs/rain-reference.png`。

```text
Use case: game-asset. Edit the first supplied image, the featureless transparent bust head of Rain, into a matching interchangeable head layer turned by about 20 degrees so the nose points toward the viewer’s right side of the image. Image two is the character design sheet for identity only. Rain has chocolate-brown tousled short hair, a prominent curved ahoge, orange streak on the viewer's left, a large round peach-toned face, crisp dark anime inks and clean cel shading. Preserve the reference's type of rendering, hair cuts, hair color and pattern, orange streak, ear design and cheek shading. A single cutout from complete ahoge to chin, including ears and all hair around the face. The head is a very slight three-quarter turn, with both cheek planes visible. Keep the head upright with no tilt. The forehead and the cheeks should be peach color, and the plane of the nose can be indicated with one subtle highlight. Keep the eye sockets and mouth area completely blank skin. No eyes, eyelashes, eyebrows, eye holes, mouth, neck, choker, clothes, marks, text, accessories or outline around the empty eye area. Single centered isolated square asset with a genuine transparent background.
```

### `parts/eyes-alert.png`

入力画像（指定順） 引き継ぎ素材の「開いた目」 → `.refs/rain-full/10-notify.png`。

```text
Use case: game-asset. Make one reusable pair of isolated anime eye overlays for Rain. Input one is the master isolated eye overlay for scale and spacing; input two is a finished sprite showing the desired mood. Draw both eyes distinctly alert and slightly taller open, irises looking straight ahead. Preserve the clean warm near-black linework, position, width and spacing of the two eyes. Preserve the slate-gray iris on open eyes with ivory sclera and tiny reflected highlights. Center both eyes on one even baseline. Closed eyelids are single smooth tapered continuous strokes with minimal lashes. Preserve real alpha in the empty gap and around both eyes. Output one isolated left and right eye pair in a transparent square PNG. Do not include brows, skin, hair, lids outside the distinct eye artwork, cheeks, nose, shadow, marks or lettering.
```

### `parts/eyes-blink.png`

入力画像（指定順） 引き継ぎ素材の「まばたきの目」 → 引き継ぎ素材の「待機バスト」。

```text
Use case: game-asset. Reproduce the first image as one isolated pair of interchangeable blinking anime eyes for Rain. Image two is the character to match. Preserve their relaxed natural upper lid contours and confident warm-black tapered strokes. Draw two mild shallow closed contours for a passing blink with minimal lashes, each exactly in place of an open eye, with an entirely transparent gap and transparent surroundings. Output only the closed eye pair. No eyebrows, skin, cheeks, hair, nose, text or effects.
```

### `parts/eyes-happy.png`

入力画像（指定順） 引き継ぎ素材の「閉じた目」 → `.refs/rain-full/08-happy.png`。

```text
Use case: game-asset. Make one reusable pair of isolated anime eye overlays for Rain. Input one is the master isolated eye overlay for scale and spacing; input two is a finished sprite showing the desired mood. Draw two closed happy eyebrows-free eyes with lifted centers, as smooth strong upward arches (∩ ∩). Keep a small outer lash on each and use the same strongly tapered style as the isolated reference. Preserve the clean warm near-black linework, position, width and spacing of the two eyes. Preserve the slate-gray iris on open eyes with ivory sclera and tiny reflected highlights. Center both eyes on one even baseline. Closed eyelids are single smooth tapered continuous strokes with minimal lashes. Preserve real alpha in the empty gap and around both eyes. Output one isolated left and right eye pair in a transparent square PNG. Do not include brows, skin, hair, lids outside the distinct eye artwork, cheeks, nose, shadow, marks or lettering.
```

### `parts/eyes-listen.png`

入力画像（指定順） 引き継ぎ素材の「開いた目」 → `.refs/rain-full/04-listen.png`。

```text
Use case: game-asset. Make one reusable pair of isolated anime eye overlays for Rain. Input one is the master isolated eye overlay for scale and spacing; input two is a finished sprite showing the desired mood. Draw both calm open eyes with the irises glancing gently toward the viewer’s right. The eyes are attentive and composed. Preserve the clean warm near-black linework, position, width and spacing of the two eyes. Preserve the slate-gray iris on open eyes with ivory sclera and tiny reflected highlights. Center both eyes on one even baseline. Closed eyelids are single smooth tapered continuous strokes with minimal lashes. Preserve real alpha in the empty gap and around both eyes. Output one isolated left and right eye pair in a transparent square PNG. Do not include brows, skin, hair, lids outside the distinct eye artwork, cheeks, nose, shadow, marks or lettering.
```

### `parts/eyes-neutral.png`

入力画像（指定順） 引き継ぎ素材の「開いた目」 → 引き継ぎ素材の「待機バスト」。

```text
Use case: game-asset. Reproduce the first image as one isolated pair of interchangeable neutral anime eyes for Rain. Image two is the character in context. Two frontal open slate-gray eyes, pupils looking directly ahead, pale ivory whites, pinpoint highlights, delicate warm dark upper eyelash line. Preserve the sizes, widths, baseline, gaze, linework and spacing of the first image. The gap and space around the eyes must be truly transparent. Output only both isolated eyes, with no eyebrow, facial skin, blush, face, hair, text, marks or shadows.
```

### `parts/eyes-sleep.png`

入力画像（指定順） 引き継ぎ素材の「閉じた目」 → `.refs/rain-full/03-sleep.png`。

```text
Use case: game-asset. Make one reusable pair of isolated anime eye overlays for Rain. Input one is the master isolated eye overlay for scale and spacing; input two is a finished sprite showing the desired mood. Draw both closed relaxed sleeping eyes, entirely as two plain subtle shallow downward-curving upper eyelid lines, a slight droop at the outer corners. Keep ends tapered without exaggerated lashes. Preserve the clean warm near-black linework, position, width and spacing of the two eyes. Preserve the slate-gray iris on open eyes with ivory sclera and tiny reflected highlights. Center both eyes on one even baseline. Closed eyelids are single smooth tapered continuous strokes with minimal lashes. Preserve real alpha in the empty gap and around both eyes. Output one isolated left and right eye pair in a transparent square PNG. Do not include brows, skin, hair, lids outside the distinct eye artwork, cheeks, nose, shadow, marks or lettering.
```

### `parts/eyes-think.png`

入力画像（指定順） 引き継ぎ素材の「開いた目」 → `.refs/rain-full/05-think.png`。

```text
Use case: game-asset. Make one reusable pair of isolated anime eye overlays for Rain. Input one is the master isolated eye overlay for scale and spacing; input two is a finished sprite showing the desired mood. Draw both open eyes with both irises looking up slightly and toward the viewer's right. The gaze should read as pondering and both upper highlights remain visible. Preserve the clean warm near-black linework, position, width and spacing of the two eyes. Preserve the slate-gray iris on open eyes with ivory sclera and tiny reflected highlights. Center both eyes on one even baseline. Closed eyelids are single smooth tapered continuous strokes with minimal lashes. Preserve real alpha in the empty gap and around both eyes. Output one isolated left and right eye pair in a transparent square PNG. Do not include brows, skin, hair, lids outside the distinct eye artwork, cheeks, nose, shadow, marks or lettering.
```

### `parts/eyes-troubled.png`

入力画像（指定順） 引き継ぎ素材の「開いた目」 → `.refs/rain-full/09-troubled.png`。

```text
Use case: game-asset. Make one reusable pair of isolated anime eye overlays for Rain. Input one is the master isolated eye overlay for scale and spacing; input two is a finished sprite showing the desired mood. Draw both medium-open worried eyes with the inner ends of the upper lids raised slightly and the gray iris placement subtly off center. Preserve the clean warm near-black linework, position, width and spacing of the two eyes. Preserve the slate-gray iris on open eyes with ivory sclera and tiny reflected highlights. Center both eyes on one even baseline. Closed eyelids are single smooth tapered continuous strokes with minimal lashes. Preserve real alpha in the empty gap and around both eyes. Output one isolated left and right eye pair in a transparent square PNG. Do not include brows, skin, hair, lids outside the distinct eye artwork, cheeks, nose, shadow, marks or lettering.
```

### `parts/eyes-wink.png`

入力画像（指定順） 引き継ぎ素材の「開いた目」 → `.refs/rain-full/01-idle.png`。

```text
Use case: game-asset. Make one reusable pair of isolated anime eye overlays for Rain. Input one is the master isolated eye overlay for scale and spacing; input two is a finished sprite showing the desired mood. Draw one bright open eye on the left as seen by the viewer and one playful winking closed eyelid on the right. Keep the wink centered vertically on the original right eye's iris center. Preserve the clean warm near-black linework, position, width and spacing of the two eyes. Preserve the slate-gray iris on open eyes with ivory sclera and tiny reflected highlights. Center both eyes on one even baseline. Closed eyelids are single smooth tapered continuous strokes with minimal lashes. Preserve real alpha in the empty gap and around both eyes. Output one isolated left and right eye pair in a transparent square PNG. Do not include brows, skin, hair, lids outside the distinct eye artwork, cheeks, nose, shadow, marks or lettering.
```

### `parts/brows-cheerful.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/08-happy.png`。

```text
Use case: game-asset. Create one isolated pair of eyebrows for a cel-shaded anime watch sprite of Rain. The first image gives the face shape and dark chocolate color; the second image gives the expression. Draw two upturned lively low arches with lifted outer tails for joy. Both strokes should be short natural tapered warm dark brown shapes, softly rounded with no independent outer outline. Each stroke should be roughly a third to half the width of one open eye in the reference, spaced at normal separate eyebrow distance. Show exactly two strokes and make everything else genuinely transparent, including the gap. Square raster. Omit eyes, face, eyelids, skin, hair, blush, shadows, text or symbols.
```

### `parts/brows-curious.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/04-listen.png`。

```text
Use case: game-asset. Create one isolated pair of eyebrows for a cel-shaded anime watch sprite of Rain. The first image gives the face shape and dark chocolate color; the second image gives the expression. Raise just the viewer-right eyebrow into a subtle inquisitive arch, with the viewer-left brow flatter and a little lower. Both strokes should be short natural tapered warm dark brown shapes, softly rounded with no independent outer outline. Each stroke should be roughly a third to half the width of one open eye in the reference, spaced at normal separate eyebrow distance. Show exactly two strokes and make everything else genuinely transparent, including the gap. Square raster. Omit eyes, face, eyelids, skin, hair, blush, shadows, text or symbols.
```

### `parts/brows-neutral.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/01-idle.png`。

```text
Use case: game-asset. Create one isolated pair of eyebrows for a cel-shaded anime watch sprite of Rain. The first image gives the face shape and dark chocolate color; the second image gives the expression. Draw two shallow evenly placed relaxed arches, both softly tapering outward. Both strokes should be short natural tapered warm dark brown shapes, softly rounded with no independent outer outline. Each stroke should be roughly a third to half the width of one open eye in the reference, spaced at normal separate eyebrow distance. Show exactly two strokes and make everything else genuinely transparent, including the gap. Square raster. Omit eyes, face, eyelids, skin, hair, blush, shadows, text or symbols.
```

### `parts/brows-worried.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/09-troubled.png`。

```text
Use case: game-asset. Create one isolated pair of eyebrows for a cel-shaded anime watch sprite of Rain. The first image gives the face shape and dark chocolate color; the second image gives the expression. Turn the inner ends of both brows upward with a gentle slope toward the lower outer ends, readable as mild worry. Both strokes should be short natural tapered warm dark brown shapes, softly rounded with no independent outer outline. Each stroke should be roughly a third to half the width of one open eye in the reference, spaced at normal separate eyebrow distance. Show exactly two strokes and make everything else genuinely transparent, including the gap. Square raster. Omit eyes, face, eyelids, skin, hair, blush, shadows, text or symbols.
```

### `parts/mouth-laugh.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/08-happy.png`。

```text
Use case: game-asset. Create one isolated interchangeable mouth sprite for Rain. Image one is the reference for the anime outline and warm shade; image two shows the requested expression in full context. Zoom in to show only one mouth shape as artwork on genuine transparent alpha, centered, clean dark warm-brown outline and soft, restrained cel shading. Draw a broad joyful open laugh, rounded bowl-shaped with raised corners, visible subdued peach tongue and thin top tooth strip. Omit all skin, cheek, outer lip shading, nose, chin, eyes, face, letters, logos, props and symbols. The whole mouth must be isolated and completely transparent all around. One asset, one mouth.
```

### `parts/mouth-neutral.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/04-listen.png`。

```text
Use case: game-asset. Create one isolated interchangeable mouth sprite for Rain. Image one is the reference for the anime outline and warm shade; image two shows the requested expression in full context. Zoom in to show only one mouth shape as artwork on genuine transparent alpha, centered, clean dark warm-brown outline and soft, restrained cel shading. Draw one short almost straight closed stroke with relaxed softly tapering corners. Omit all skin, cheek, outer lip shading, nose, chin, eyes, face, letters, logos, props and symbols. The whole mouth must be isolated and completely transparent all around. One asset, one mouth.
```

### `parts/mouth-notify.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/10-notify.png`。

```text
Use case: game-asset. Create one isolated interchangeable mouth sprite for Rain. Image one is the reference for the anime outline and warm shade; image two shows the requested expression in full context. Zoom in to show only one mouth shape as artwork on genuine transparent alpha, centered, clean dark warm-brown outline and soft, restrained cel shading. Draw a bright moderately wide open smile with one lifted corner, warm inner shading and a sliver of upper teeth. Omit all skin, cheek, outer lip shading, nose, chin, eyes, face, letters, logos, props and symbols. The whole mouth must be isolated and completely transparent all around. One asset, one mouth.
```

### `parts/mouth-sleep.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/03-sleep.png`。

```text
Use case: game-asset. Create one isolated interchangeable mouth sprite for Rain. Image one is the reference for the anime outline and warm shade; image two shows the requested expression in full context. Zoom in to show only one mouth shape as artwork on genuine transparent alpha, centered, clean dark warm-brown outline and soft, restrained cel shading. Draw just a very small gently parted, relaxed horizontal oval, dark interior and barely visible muted warm tongue. Omit all skin, cheek, outer lip shading, nose, chin, eyes, face, letters, logos, props and symbols. The whole mouth must be isolated and completely transparent all around. One asset, one mouth.
```

### `parts/mouth-smile.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/01-idle.png`。

```text
Use case: game-asset. Create one isolated interchangeable mouth sprite for Rain. Image one is the reference for the anime outline and warm shade; image two shows the requested expression in full context. Zoom in to show only one mouth shape as artwork on genuine transparent alpha, centered, clean dark warm-brown outline and soft, restrained cel shading. Draw one thin closed shallow U-shaped smile stroke with softly upturned tapering corners. Omit all skin, cheek, outer lip shading, nose, chin, eyes, face, letters, logos, props and symbols. The whole mouth must be isolated and completely transparent all around. One asset, one mouth.
```

### `parts/mouth-talk-wide.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/07-talk-2.png`。

```text
Use case: game-asset. Create one isolated interchangeable mouth sprite for Rain. Image one is the reference for the anime outline and warm shade; image two shows the requested expression in full context. Zoom in to show only one mouth shape as artwork on genuine transparent alpha, centered, clean dark warm-brown outline and soft, restrained cel shading. Draw a horizontally wide open vowel shape with deep maroon interior, a thin upper tooth strip and a subdued peach tongue. Keep corners slightly raised and the shape lower than a laugh. Omit all skin, cheek, outer lip shading, nose, chin, eyes, face, letters, logos, props and symbols. The whole mouth must be isolated and completely transparent all around. One asset, one mouth.
```

### `parts/mouth-talk.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/06-talk.png`。

```text
Use case: game-asset. Create one isolated interchangeable mouth sprite for Rain. Image one is the reference for the anime outline and warm shade; image two shows the requested expression in full context. Zoom in to show only one mouth shape as artwork on genuine transparent alpha, centered, clean dark warm-brown outline and soft, restrained cel shading. Draw a tiny slightly rounded open shape for a small speaking vowel, deep warm interior and a subtle pink tongue. The mouth is narrow. Omit all skin, cheek, outer lip shading, nose, chin, eyes, face, letters, logos, props and symbols. The whole mouth must be isolated and completely transparent all around. One asset, one mouth.
```

### `parts/mouth-think.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/05-think.png`。

```text
Use case: game-asset. Create one isolated interchangeable mouth sprite for Rain. Image one is the reference for the anime outline and warm shade; image two shows the requested expression in full context. Zoom in to show only one mouth shape as artwork on genuine transparent alpha, centered, clean dark warm-brown outline and soft, restrained cel shading. Draw one tiny closed asymmetric line, softly curved, with one corner lowered as if pondering. Omit all skin, cheek, outer lip shading, nose, chin, eyes, face, letters, logos, props and symbols. The whole mouth must be isolated and completely transparent all around. One asset, one mouth.
```

### `parts/mouth-worried.png`

入力画像（指定順） 引き継ぎ素材の「待機バスト」 → `.refs/rain-full/09-troubled.png`。

```text
Use case: game-asset. Create one isolated interchangeable mouth sprite for Rain. Image one is the reference for the anime outline and warm shade; image two shows the requested expression in full context. Zoom in to show only one mouth shape as artwork on genuine transparent alpha, centered, clean dark warm-brown outline and soft, restrained cel shading. Draw one little closed warm-brown wavering frown with a shallow central dip and no extra lines. Omit all skin, cheek, outer lip shading, nose, chin, eyes, face, letters, logos, props and symbols. The whole mouth must be isolated and completely transparent all around. One asset, one mouth.
```

</details>
