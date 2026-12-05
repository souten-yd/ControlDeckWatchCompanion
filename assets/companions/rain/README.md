# レインのアニメーション

Watch Companion 用の全身スプライト。全コマを 466×466 の RGBA PNG に統一し、不透明または半透明の画素から各辺まで 40 px 以上を確保した。縮小倍率を全コマでそろえ、両足を中央に寄せて靴底の基準位置をそろえた。

| ファイル | コマ名 | 動作 |
| --- | --- | --- |
| [01-idle.png](01-idle.png) | 待機 | 正面を向き、手を下ろして小さくほほえむ。 |
| [02-blink.png](02-blink.png) | まばたき | 待機姿勢のまま、両まぶたを閉じる。 |
| [03-sleep.png](03-sleep.png) | 眠る | 立ったままうとうとし、目を閉じて口をわずかに開ける。 |
| [04-listen.png](04-listen.png) | 聞く | 耳に片手を添え、相手の話に耳を傾ける。 |
| [05-think.png](05-think.png) | 考える | あごに片手を添え、視線を上に向ける。 |
| [06-talk.png](06-talk.png) | 話す | 口を小さく丸く開けて話す。 |
| [07-talk-2.png](07-talk-2.png) | 話す2 | 口を横に広く開けて話す。 |
| [08-happy.png](08-happy.png) | 喜ぶ | 肩の近くで両手を握り、目を細めて笑う。 |
| [09-troubled.png](09-troubled.png) | 困る | 困った表情で、片方の手のひらを上に向ける。 |
| [10-notify.png](10-notify.png) | 知らせる | 人差し指を立て、明るい表情で知らせる。 |

## 生成指示文

Codex 組み込みの画像生成を使用し、全コマで透過背景を指定した。待機コマでは `.refs/rain-reference.png` を人物の参照に使用し、残り9コマでは待機コマの生成直後の画像を編集元に使用した。

### 01-idle.png（待機）

```text
Create one finished raster sprite for the idle frame of Rain, a bright sporty boyish anime chibi companion. Use the supplied character reference sheet solely for identity, hair, face, and clothing silhouette; match the person and the chibi proportions visible in its bottom right. Full-body 2.3-head-tall chibi, facing camera almost straight-on, oversized head and sneakers, feet slightly apart, relaxed hands resting low by sides, large slate-gray eyes looking forward, small warm closed-mouth smile. Very dark chocolate-brown short tousled hair with a prominent curved ahoge and a vivid orange lock on the viewer's left fringe. Open black hooded jacket with bright orange lining and subtle orange piping, plain white T-shirt, black shorts, black choker, black socks and chunky white/black sneakers with orange laces. Warm skin, confident friendly personality. Refined clean dark outlines, anime cel shading, crisp readable shapes at watch size. One single centered sprite, genuinely transparent background, complete ahoge and both soles visible, leave at least ten percent blank margin on all sides. Only the character: no props, text, lettering, logos, labels, brand marks, surrounding symbols, shadow, border, or backdrop. All clothing and shoes are unbranded.
```

### 02-blink.png（まばたき）

```text
Edit the supplied finished idle sprite into one animation frame of the very same Rain character. Treat the input as a locked animation model and retain its hair outline and orange fringe lock on the viewer's left, dark chocolate short tousled hair and curved ahoge, face proportions and gray iris color, skin tone, black and orange hooded jacket, plain white T-shirt, black shorts, black choker, black socks, and chunky black and white shoes with orange laces. Match the supplied sprite's refined anime cel shading, line weights, colors, near-front camera, full-body 2.3-head proportions, and the positions and apparent sizes of both shoes, hips and head. Preserve the bottom half of the sprite as closely as possible. Pose and expression change: Close both eyes into narrow natural relaxed curved upper eyelid lines for a quick blink. Preserve the exact small idle smile, the same upright head angle, relaxed arms and full body. Output one single full-body centered cutout on a genuinely transparent background with ample blank margin and fully visible hair tips and shoe soles. Omit props, ground shadow, text, letters, logos, brand marks, icons, floating marks and extra scenery.
```

### 03-sleep.png（眠る）

```text
Edit the supplied finished idle sprite into one animation frame of the very same Rain character. Treat the input as a locked animation model and retain its hair outline and orange fringe lock on the viewer's left, dark chocolate short tousled hair and curved ahoge, face proportions and gray iris color, skin tone, black and orange hooded jacket, plain white T-shirt, black shorts, black choker, black socks, and chunky black and white shoes with orange laces. Match the supplied sprite's refined anime cel shading, line weights, colors, near-front camera, full-body 2.3-head proportions, and the positions and apparent sizes of both shoes, hips and head. Preserve the bottom half of the sprite as closely as possible. Pose and expression change: Rain dozes gently while standing with both feet planted. Draw relaxed gently closed eyes, a tiny softly parted mouth, and a very subtle downward head inclination. Let the arms rest loose at the sides. The pose should feel sleepy and peaceful. Output one single full-body centered cutout on a genuinely transparent background with ample blank margin and fully visible hair tips and shoe soles. Omit props, ground shadow, text, letters, logos, brand marks, icons, floating marks and extra scenery.
```

### 04-listen.png（聞く）

```text
Edit the supplied finished idle sprite into one animation frame of the very same Rain character. Treat the input as a locked animation model and retain its hair outline and orange fringe lock on the viewer's left, dark chocolate short tousled hair and curved ahoge, face proportions and gray iris color, skin tone, black and orange hooded jacket, plain white T-shirt, black shorts, black choker, black socks, and chunky black and white shoes with orange laces. Match the supplied sprite's refined anime cel shading, line weights, colors, near-front camera, full-body 2.3-head proportions, and the positions and apparent sizes of both shoes, hips and head. Preserve the bottom half of the sprite as closely as possible. Pose and expression change: Rain listens closely with bright slate-gray eyes slightly wider, a tiny closed neutral smile, a very slight inquisitive head tilt, and the open hand on the viewer's right raised loosely beside the corresponding ear. Keep the other arm relaxed. Output one single full-body centered cutout on a genuinely transparent background with ample blank margin and fully visible hair tips and shoe soles. Omit props, ground shadow, text, letters, logos, brand marks, icons, floating marks and extra scenery.
```

### 05-think.png（考える）

```text
Edit the supplied finished idle sprite into one animation frame of the very same Rain character. Treat the input as a locked animation model and retain its hair outline and orange fringe lock on the viewer's left, dark chocolate short tousled hair and curved ahoge, face proportions and gray iris color, skin tone, black and orange hooded jacket, plain white T-shirt, black shorts, black choker, black socks, and chunky black and white shoes with orange laces. Match the supplied sprite's refined anime cel shading, line weights, colors, near-front camera, full-body 2.3-head proportions, and the positions and apparent sizes of both shoes, hips and head. Preserve the bottom half of the sprite as closely as possible. Pose and expression change: Rain is thinking. Angle the large slate-gray eyes up and sideways, raise one brow slightly, give a small closed contemplative mouth, and rest the knuckles of one hand lightly under the chin. The other arm stays low. Output one single full-body centered cutout on a genuinely transparent background with ample blank margin and fully visible hair tips and shoe soles. Omit props, ground shadow, text, letters, logos, brand marks, icons, floating marks and extra scenery.
```

### 06-talk.png（話す）

```text
Edit the supplied finished idle sprite into one animation frame of the very same Rain character. Treat the input as a locked animation model and retain its hair outline and orange fringe lock on the viewer's left, dark chocolate short tousled hair and curved ahoge, face proportions and gray iris color, skin tone, black and orange hooded jacket, plain white T-shirt, black shorts, black choker, black socks, and chunky black and white shoes with orange laces. Match the supplied sprite's refined anime cel shading, line weights, colors, near-front camera, full-body 2.3-head proportions, and the positions and apparent sizes of both shoes, hips and head. Preserve the bottom half of the sprite as closely as possible. Pose and expression change: Rain is speaking amicably. Use a small open rounded speaking mouth with a dark interior and subtle pink tongue, gray eyes open and facing the camera, both arms low at the sides, and a warm lively expression. Output one single full-body centered cutout on a genuinely transparent background with ample blank margin and fully visible hair tips and shoe soles. Omit props, ground shadow, text, letters, logos, brand marks, icons, floating marks and extra scenery.
```

### 07-talk-2.png（話す2）

```text
Edit the supplied finished idle sprite into one animation frame of the very same Rain character. Treat the input as a locked animation model and retain its hair outline and orange fringe lock on the viewer's left, dark chocolate short tousled hair and curved ahoge, face proportions and gray iris color, skin tone, black and orange hooded jacket, plain white T-shirt, black shorts, black choker, black socks, and chunky black and white shoes with orange laces. Match the supplied sprite's refined anime cel shading, line weights, colors, near-front camera, full-body 2.3-head proportions, and the positions and apparent sizes of both shoes, hips and head. Preserve the bottom half of the sprite as closely as possible. Pose and expression change: Rain is on a second phoneme while speaking. Open the mouth wider horizontally like a friendly speaking A vowel, with a soft tongue and a narrow upper tooth line, gray eyes open and facing the camera, both arms low at the sides. Keep the facial expression close to the idle image so it can alternate with the small speaking mouth frame. Output one single full-body centered cutout on a genuinely transparent background with ample blank margin and fully visible hair tips and shoe soles. Omit props, ground shadow, text, letters, logos, brand marks, icons, floating marks and extra scenery.
```

### 08-happy.png（喜ぶ）

```text
Edit the supplied finished idle sprite into one animation frame of the very same Rain character. Treat the input as a locked animation model and retain its hair outline and orange fringe lock on the viewer's left, dark chocolate short tousled hair and curved ahoge, face proportions and gray iris color, skin tone, black and orange hooded jacket, plain white T-shirt, black shorts, black choker, black socks, and chunky black and white shoes with orange laces. Match the supplied sprite's refined anime cel shading, line weights, colors, near-front camera, full-body 2.3-head proportions, and the positions and apparent sizes of both shoes, hips and head. Preserve the bottom half of the sprite as closely as possible. Pose and expression change: Rain beams with joy, with crescent-squint eyes, a cheerful wide open laugh, a light blush, and two small closed fists lifted around shoulder level in a compact celebration. Keep both feet planted and the head at idle height. Output one single full-body centered cutout on a genuinely transparent background with ample blank margin and fully visible hair tips and shoe soles. Omit props, ground shadow, text, letters, logos, brand marks, icons, floating marks and extra scenery.
```

### 09-troubled.png（困る）

```text
Edit the supplied finished idle sprite into one animation frame of the very same Rain character. Treat the input as a locked animation model and retain its hair outline and orange fringe lock on the viewer's left, dark chocolate short tousled hair and curved ahoge, face proportions and gray iris color, skin tone, black and orange hooded jacket, plain white T-shirt, black shorts, black choker, black socks, and chunky black and white shoes with orange laces. Match the supplied sprite's refined anime cel shading, line weights, colors, near-front camera, full-body 2.3-head proportions, and the positions and apparent sizes of both shoes, hips and head. Preserve the bottom half of the sprite as closely as possible. Pose and expression change: Rain looks mildly troubled, with large gray eyes looking slightly sideways, inward-lifted worried eyebrows, and a small wavy closed frown. Give the shoulders a small apologetic shrug with one palm loosely opening at waist height. Keep the mood endearing and understated. Output one single full-body centered cutout on a genuinely transparent background with ample blank margin and fully visible hair tips and shoe soles. Omit props, ground shadow, text, letters, logos, brand marks, icons, floating marks and extra scenery.
```

### 10-notify.png（知らせる）

```text
Edit the supplied finished idle sprite into one animation frame of the very same Rain character. Treat the input as a locked animation model and retain its hair outline and orange fringe lock on the viewer's left, dark chocolate short tousled hair and curved ahoge, face proportions and gray iris color, skin tone, black and orange hooded jacket, plain white T-shirt, black shorts, black choker, black socks, and chunky black and white shoes with orange laces. Match the supplied sprite's refined anime cel shading, line weights, colors, near-front camera, full-body 2.3-head proportions, and the positions and apparent sizes of both shoes, hips and head. Preserve the bottom half of the sprite as closely as possible. Pose and expression change: Rain is excited to share a notification. Show alert wide slate-gray eyes, a small friendly open smile, and one hand lifted beside the head with the index finger pointing upward. Keep the other arm relaxed. The raised hand stays below the tip of the hair tuft. Output one single full-body centered cutout on a genuinely transparent background with ample blank margin and fully visible hair tips and shoe soles. Omit props, ground shadow, text, letters, logos, brand marks, icons, floating marks and extra scenery.
```

## 差し替えパーツ

`parts/` の全26点は、全身コマと同じ 466×466 の RGBA PNG。各画像を同じ左上原点 `(0, 0)` に置き、`body` → `head-*` → `brows-*` → `eyes-*` → `mouth-*` の順に重ねる。左右は画面から見た方向で、どの頭にも同じ眉・目・口を使える。

| レイヤー | ファイル名（拡張子 `.png`） | 種類 |
| --- | --- | --- |
| 胴体 | `body` | 待機姿勢 |
| 頭 | `head-front`、`head-left`、`head-right` | 正面、左向き、右向き |
| 眉 | `brows-neutral`、`brows-curious`、`brows-worried`、`brows-cheerful` | 通常、興味、困る、喜ぶ |
| 目 | `eyes-neutral`、`eyes-blink`、`eyes-sleep`、`eyes-listen`、`eyes-think`、`eyes-happy`、`eyes-troubled`、`eyes-alert`、`eyes-wink` | 通常、まばたき、眠る、聞く、考える、喜ぶ、困る、知らせる、ウィンク |
| 口 | `mouth-neutral`、`mouth-smile`、`mouth-sleep`、`mouth-think`、`mouth-talk`、`mouth-talk-wide`、`mouth-laugh`、`mouth-worried`、`mouth-notify` | 通常、微笑む、眠る、考える、話す、話す2、笑う、困る、知らせる |

### パーツの生成指示文

Codex 組み込みの画像生成に既存の全身コマまたは生成済みのパーツを渡し、各レイヤーを個別に生成した。生成画像の半透明の微小な残りを取り除き、縦横比を保って縮小し、透過キャンバスの共通座標に配置した。

<details>
<summary>全26点の入力画像と生成指示文</summary>

**head-front.png**

入力画像（指定順） `01-idle.png`。

```text
Use case: precise-object-edit. Create the front-facing reusable head layer for the supplied Rain idle sprite. Use the supplied PNG as the edit target and preserve its exact full square canvas placement, scale, near-front perspective, hair outline, prominent curved ahoge, orange streak on the viewer’s left, ears, jawline, and clean shaded anime render. Keep only the hair, ears, and complete face down to its chin, including the existing orange hair tips. Delete the neck, choker, hood, torso and rest of the body to true transparency. Completely remove the eyes, eyelashes, eyebrows, blush marks and mouth and carefully restore the surrounding warm skin shading in those areas, including under the existing hair fringe. Keep the nose shading. This blank face will receive separate interchangeable eyes, eyebrows and mouth overlays, so the face landmarks and hair positioning must stay aligned with the original. Do not center or enlarge the head. Return one layer with a genuinely transparent background. No text, props, symbols, shadows or marks.
```

**body.png**

入力画像（指定順） `01-idle.png`。

```text
Use case: precise-object-edit. Make the reusable body layer for the supplied Rain idle animation sprite. The supplied PNG is the edit target. Preserve the existing near-front stance, exact scale and square canvas positions of both shoe soles, hips, hands, shoulders and hood. Keep the choker, a small piece of neck extending above the choker to sit under a separate head layer, the black hooded jacket with bright orange lining, blank white T-shirt, black shorts, socks and chunky white-black shoes with orange laces. Remove the entire head, jaw and hair to real transparency, and reconstruct the collar edges where they were occluded. The space above the neck must be entirely transparent. Do not recenter or enlarge the body. Keep the original clean anime shading, pose, and color palette. No shadows, props, letters, logos, or marks. Return a single isolated layer on a truly transparent square canvas.
```

**head-left.png**

入力画像（指定順） `parts/head-front.png`、`01-idle.png`。

```text
Use case: precise-object-edit. The first input is the blank front head layer of Rain, the edit target. The second input is the whole idle sprite as a reference for identity and the neck connection. Make a reusable head variant facing very slightly toward the viewer's left, with yaw around 10 degrees. Maintain the existing head scale and square canvas position. Keep the chin at the same height above the choker and center the neck contact over the same point. Match the dark chocolate tousled short hair, ahoge, vivid orange fringe lock on the same side, jawline, ears, warm skin, outlines and shading. Keep the skin blank with no eyes, eyebrows, blush marks or mouth so it can accept separate overlay layers. Keep only the nose shading, subtly turned toward the viewer's left. Keep the eye and mouth areas at the same height and the face close to centered, suitable for reuse with the same front-facing expression overlays. Return the single head, with no neck or body and full true transparency everywhere outside the head. No text, logos, or props.
```

**head-right.png**

入力画像（指定順） `parts/head-front.png`、`01-idle.png`。

```text
Use case: precise-object-edit. The first input is the blank front head layer of Rain, the edit target. The second input is the whole idle sprite as a reference for identity and the neck connection. Make a reusable head variant facing very slightly toward the viewer's right, with yaw around 10 degrees. Maintain the existing head scale and square canvas position. Keep the chin at the same height above the choker and center the neck contact over the same point. Match the dark chocolate tousled short hair, ahoge, vivid orange fringe lock on the same side, jawline, ears, warm skin, outlines and shading. Keep the skin blank with no eyes, eyebrows, blush marks or mouth so it can accept separate overlay layers. Keep only the nose shading, subtly turned toward the viewer's right. Keep the eye and mouth areas at the same height and the face close to centered, suitable for reuse with the same front-facing expression overlays. Return the single head, with no neck or body and full true transparency everywhere outside the head. No text, logos, or props.
```

**eyes-neutral.png**

入力画像（指定順） `01-idle.png`。

```text
Use case: precise-object-edit. Create a transparent layer containing only the two gray anime eyes of the supplied Rain idle sprite. The supplied sprite is the edit target. Preserve the two open slate gray irises, charcoal pupils, dark upper eyelashes, white highlights, ivory sclera and eyelid outlines. Preserve the original orientation, eye pair proportions, spacing and on-canvas position. Completely remove the head, skin, nose, mouth, eyebrows, hair, body and every other feature to actual transparency. The eyes must be two separate clusters with a wholly transparent gap between them and no skin, guide marks, labels or shadow. Keep both complete eyes, fully readable and matching the reference visual style. Do not enlarge, crop or recenter the pair. Return one square PNG with genuinely transparent background.
```

**brows-neutral.png**

入力画像（指定順） `01-idle.png`。

```text
Use case: precise-object-edit. Create one interchangeable eyebrow layer for the Rain idle sprite, using the supplied sprite as the edit target and style reference. Keep only an isolated pair of thin gently arcing dark warm-brown anime eyebrow strokes, with a relaxed friendly expression and the same spacing and thickness as Rain's visible eyebrows. Each eyebrow is tapered at both ends. Supply complete matching eyebrows even if a tip is occluded in the reference. Completely erase the hair, face, skin, eyes, nose, mouth, body, and every other element to actual transparency. Transparent gap between the eyebrows. No labels, marks, shadows, or props. Return only the two eyebrow strokes in a single genuinely transparent square PNG.
```

**mouth-smile.png**

入力画像（指定順） `01-idle.png`。

```text
Use case: precise-object-edit. Make the interchangeable neutral smile mouth overlay for the supplied Rain idle sprite. Keep only the very small, shallow curved, closed, friendly anime smile line that belongs to the chibi character in the reference. Warm deep-brown clean fine stroke with soft natural taper, slight rise at both ends. No lips, teeth, tongue, face, cheeks, skin, hair, eyes, nose, facial shading, clothing, lettering, surrounding marks or frame. The result contains exactly one simple closed smile line on a truly transparent square raster canvas, for placement on the blank reusable head.
```

**mouth-talk.png**

入力画像（指定順） `06-talk.png`。

```text
Use case: precise-object-edit. Create just the interchangeable little speaking mouth layer of Rain, matching the open mouth visible in the supplied chibi talking frame. Single small rounded open mouth oriented horizontally, one cohesive shape: thin warm-brown outline, deep warm maroon interior, with its restrained peach-pink tongue at the lower edge. Keep the size relationship between opening width and height as shown in the reference. The outside of the mouth outline must be genuinely transparent. Completely omit skin, cheeks, lips outside the outline, head, hair, eyes, nose, clothing, and all other marks. Output one transparent square PNG with one isolated anime mouth opening.
```

**eyes-blink.png**

入力画像（指定順） `02-blink.png`、`parts/eyes-neutral.png`。

```text
Use case: precise-object-edit. Create a transparent overlay with only the two fully closed blinking eyelid marks for Rain. The first input shows the blinking expression to reproduce. The second input shows the reusable open eyes and determines the spacing and line weight. Make two natural, relaxed, tapered upper eyelid curves with short outer lash tips, each closed eye pointing toward its outer corner. Dark warm charcoal brown anime linework. Ensure the two eyes have the same horizontal separation as the open eyes. No eyebrows, face, skin, nose, hair, cheek marks, shadow, or lettering. Return one genuinely transparent square PNG with only the two separate eyelid marks and a fully transparent gap.
```

**eyes-sleep.png**

入力画像（指定順） `parts/eyes-blink.png`、`03-sleep.png`。

```text
Use case: precise-object-edit. Edit the first image, the Rain eye overlay, into one interchangeable eye pair. The second image is a full sprite that shows the character design and expression context. Two fully closed eyes for peaceful dozing. Use softly bowed slender eyelid lines curved downward in the middle, with restrained short outer lashes. Their expression is resting rather than smiling. Match the first input's pair width, distance between eye centers, thin dark warm linework and clean anime cutout style. Closed eyes should sit at the usual iris-center height, with room for separate eyebrows above. Keep the two components separate. Omit eyebrows, skin, face, hair, nose, props and text. Return only both eyes as one transparent square PNG with real alpha and a fully transparent gap.
```

**eyes-listen.png**

入力画像（指定順） `parts/eyes-neutral.png`、`04-listen.png`。

```text
Use case: precise-object-edit. Edit the first image, the Rain eye overlay, into one interchangeable eye pair. The second image is a full sprite that shows the character design and expression context. Two open and attentive eyes looking a little toward the viewer's right. Keep the eyes softly rounded and the upper lash lines friendly. Match the first input's pair width, distance between eye centers, thin dark warm linework and clean anime cutout style. Closed eyes should sit at the usual iris-center height, with room for separate eyebrows above. Keep the two components separate. Omit eyebrows, skin, face, hair, nose, props and text. Return only both eyes as one transparent square PNG with real alpha and a fully transparent gap.
```

**eyes-think.png**

入力画像（指定順） `parts/eyes-neutral.png`、`05-think.png`。

```text
Use case: precise-object-edit. Edit the first image, the Rain eye overlay, into one interchangeable eye pair. The second image is a full sprite that shows the character design and expression context. Two medium-open eyes, with both gray pupils clearly glancing diagonally up toward the viewer's left. Keep both eyes recognizable and subtly contemplative. Match the first input's pair width, distance between eye centers, thin dark warm linework and clean anime cutout style. Closed eyes should sit at the usual iris-center height, with room for separate eyebrows above. Keep the two components separate. Omit eyebrows, skin, face, hair, nose, props and text. Return only both eyes as one transparent square PNG with real alpha and a fully transparent gap.
```

**eyes-happy.png**

入力画像（指定順） `parts/eyes-blink.png`、`08-happy.png`。

```text
Use case: precise-object-edit. Edit the first image, the Rain eye overlay, into one interchangeable eye pair. The second image is a full sprite that shows the character design and expression context. Two joyfully closed upward arching crescent eyes with a clean tapered dark line and short outer lash tips, distinct from a quick blink. Keep the curves compact, legible, and symmetrical. Match the first input's pair width, distance between eye centers, thin dark warm linework and clean anime cutout style. Closed eyes should sit at the usual iris-center height, with room for separate eyebrows above. Keep the two components separate. Omit eyebrows, skin, face, hair, nose, props and text. Return only both eyes as one transparent square PNG with real alpha and a fully transparent gap.
```

**eyes-troubled.png**

入力画像（指定順） `parts/eyes-neutral.png`、`09-troubled.png`。

```text
Use case: precise-object-edit. Edit the first image, the Rain eye overlay, into one interchangeable eye pair. The second image is a full sprite that shows the character design and expression context. Two medium-open gray eyes with the upper eyelids slightly raised at their inner ends, the gaze tracking discreetly toward the viewer's left. Express mild worry, and keep the bottom of the eyes level. Match the first input's pair width, distance between eye centers, thin dark warm linework and clean anime cutout style. Closed eyes should sit at the usual iris-center height, with room for separate eyebrows above. Keep the two components separate. Omit eyebrows, skin, face, hair, nose, props and text. Return only both eyes as one transparent square PNG with real alpha and a fully transparent gap.
```

**eyes-alert.png**

入力画像（指定順） `parts/eyes-neutral.png`、`10-notify.png`。

```text
Use case: precise-object-edit. Edit the first image, the Rain eye overlay, into one interchangeable eye pair. The second image is a full sprite that shows the character design and expression context. Two bright, more vertically open alert eyes, pupils looking directly ahead, with the same slate gray shades, clear ivory sclera and tiny white highlights. Match the first input's pair width, distance between eye centers, thin dark warm linework and clean anime cutout style. Closed eyes should sit at the usual iris-center height, with room for separate eyebrows above. Keep the two components separate. Omit eyebrows, skin, face, hair, nose, props and text. Return only both eyes as one transparent square PNG with real alpha and a fully transparent gap.
```

**eyes-wink.png**

入力画像（指定順） `parts/eyes-neutral.png`、`01-idle.png`。

```text
Use case: precise-object-edit. Edit the first image, the Rain eye overlay, into one interchangeable eye pair. The second image is a full sprite that shows the character design and expression context. An open eye with the original slate gray iris on the viewer's left and a playfully closed tapered upper eyelid in the same position as the open eye would occupy on the viewer's right. Preserve the open eye's original size and gaze. Match the first input's pair width, distance between eye centers, thin dark warm linework and clean anime cutout style. Closed eyes should sit at the usual iris-center height, with room for separate eyebrows above. Keep the two components separate. Omit eyebrows, skin, face, hair, nose, props and text. Return only both eyes as one transparent square PNG with real alpha and a fully transparent gap.
```

**brows-curious.png**

入力画像（指定順） `parts/brows-neutral.png`、`04-listen.png`。

```text
Use case: precise-object-edit. Edit the first input, Rain's two isolated eyebrow strokes, into one reusable eyebrow overlay. The second input gives the character and expression context. Give one eyebrow a modest upward arch to convey attentive curiosity. Keep the other close to the neutral expression and low, with the overall stroke weight unchanged. Match the original dark warm-brown shade, taper, overall width and spacing of the two eyebrows. Keep the gap transparent. Return only two independent eyebrow strokes on a square PNG with a genuinely transparent background. No eyes, hair, other facial features, skin, shadow, text or props.
```

**brows-worried.png**

入力画像（指定順） `parts/brows-neutral.png`、`09-troubled.png`。

```text
Use case: precise-object-edit. Edit the first input, Rain's two isolated eyebrow strokes, into one reusable eyebrow overlay. The second input gives the character and expression context. Raise both inner ends of the eyebrows a little for a sympathetic mild worry. Keep the pair light, short and understated. Match the original dark warm-brown shade, taper, overall width and spacing of the two eyebrows. Keep the gap transparent. Return only two independent eyebrow strokes on a square PNG with a genuinely transparent background. No eyes, hair, other facial features, skin, shadow, text or props.
```

**brows-cheerful.png**

入力画像（指定順） `parts/brows-neutral.png`、`08-happy.png`。

```text
Use case: precise-object-edit. Edit the first input, Rain's two isolated eyebrow strokes, into one reusable eyebrow overlay. The second input gives the character and expression context. Make two gently raised shallow arches with lively lifted outer tails for joy, and preserve the fine tapered style. Match the original dark warm-brown shade, taper, overall width and spacing of the two eyebrows. Keep the gap transparent. Return only two independent eyebrow strokes on a square PNG with a genuinely transparent background. No eyes, hair, other facial features, skin, shadow, text or props.
```

**mouth-sleep.png**

入力画像（指定順） `parts/mouth-talk.png`、`03-sleep.png`。

```text
Use case: precise-object-edit. Edit the first input, Rain's isolated mouth overlay, for the expression shown in the second input, the full sprite. A very small gently parted relaxed mouth, almost a soft horizontal oval opening, with a warm dark interior and minimal tongue. Sleepy and still. Use the same clean fine anime linework and warm palette. Return exactly one small isolated mouth shape or stroke on a genuinely transparent square PNG. Everything outside the outline must be transparent. Omit skin, cheeks, lips outside the outline, head, nose, hair, eyes, clothing, lettering and marks.
```

**mouth-think.png**

入力画像（指定順） `parts/mouth-smile.png`、`05-think.png`。

```text
Use case: precise-object-edit. Edit the first input, Rain's isolated mouth overlay, for the expression shown in the second input, the full sprite. A small, almost closed contemplative mouth made of a shallow, slightly asymmetric warm-brown line, with one corner lowered. Match the expression in the sprite. Use the same clean fine anime linework and warm palette. Return exactly one small isolated mouth shape or stroke on a genuinely transparent square PNG. Everything outside the outline must be transparent. Omit skin, cheeks, lips outside the outline, head, nose, hair, eyes, clothing, lettering and marks.
```

**mouth-talk-wide.png**

入力画像（指定順） `parts/mouth-talk.png`、`07-talk-2.png`。

```text
Use case: precise-object-edit. Edit the first input, Rain's isolated mouth overlay, for the expression shown in the second input, the full sprite. A small horizontally open speaking mouth for a wider vowel, with a deep warm maroon interior, a thin sliver of upper teeth and a subdued peach tongue. Wider than the small talk frame, with a single crisp outline. Use the same clean fine anime linework and warm palette. Return exactly one small isolated mouth shape or stroke on a genuinely transparent square PNG. Everything outside the outline must be transparent. Omit skin, cheeks, lips outside the outline, head, nose, hair, eyes, clothing, lettering and marks.
```

**mouth-laugh.png**

入力画像（指定順） `parts/mouth-talk.png`、`08-happy.png`。

```text
Use case: precise-object-edit. Edit the first input, Rain's isolated mouth overlay, for the expression shown in the second input, the full sprite. A wide joyful open laugh with a single soft triangular bowl-shaped outline, dark warm interior, tiny upper tooth line and peach-pink tongue, following the supplied happy sprite. Use the same clean fine anime linework and warm palette. Return exactly one small isolated mouth shape or stroke on a genuinely transparent square PNG. Everything outside the outline must be transparent. Omit skin, cheeks, lips outside the outline, head, nose, hair, eyes, clothing, lettering and marks.
```

**mouth-worried.png**

入力画像（指定順） `parts/mouth-smile.png`、`09-troubled.png`。

```text
Use case: precise-object-edit. Edit the first input, Rain's isolated mouth overlay, for the expression shown in the second input, the full sprite. One tiny closed wavy warm-brown frown with a very small central dip, enough to express an endearing concern. Draw a single cohesive fine stroke. Use the same clean fine anime linework and warm palette. Return exactly one small isolated mouth shape or stroke on a genuinely transparent square PNG. Everything outside the outline must be transparent. Omit skin, cheeks, lips outside the outline, head, nose, hair, eyes, clothing, lettering and marks.
```

**mouth-notify.png**

入力画像（指定順） `parts/mouth-talk.png`、`10-notify.png`。

```text
Use case: precise-object-edit. Edit the first input, Rain's isolated mouth overlay, for the expression shown in the second input, the full sprite. One bright small open smiling mouth, with raised corners and a warm tongue under a very subtle upper tooth edge. A cheerful notification, smaller and shallower than a laugh. Use the same clean fine anime linework and warm palette. Return exactly one small isolated mouth shape or stroke on a genuinely transparent square PNG. Everything outside the outline must be transparent. Omit skin, cheeks, lips outside the outline, head, nose, hair, eyes, clothing, lettering and marks.
```

**mouth-neutral.png**

入力画像（指定順） `parts/mouth-smile.png`、`04-listen.png`。

```text
Use case: precise-object-edit. Edit the first input, Rain's isolated mouth overlay, for the expression shown in the second input, the full sprite. One short almost straight closed warm-brown mouth line with very slightly relaxed softened corners, for an attentive listening expression. Keep the line distinct from a full smile. Use the same clean fine anime linework and warm palette. Return exactly one small isolated mouth shape or stroke on a genuinely transparent square PNG. Everything outside the outline must be transparent. Omit skin, cheeks, lips outside the outline, head, nose, hair, eyes, clothing, lettering and marks.
```

</details>

## 残作業

なし。
