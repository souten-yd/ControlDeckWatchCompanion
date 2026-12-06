#!/usr/bin/env python3
"""相棒 kizuna の素材（assets/companions/kizuna/source。souten-yd/kizuna の絵）を、時計に埋め込む 1 つの束 kizuna.pack にする。

使い方: python tools/build_kizuna_pack.py [--preview 見本の出力先]   （Pillow と numpy が要る。ビルドの前に 1 回。できた束はリポジトリに入れてある）

kizuna の素材は「全体が 1 枚の絵で、目や口だけが違う」作りで、**絵ごとに描き直されているので位置が少しずつずれる**
（髪の房も別の描き直し）。レインのように部品が最初から同じ座標に切ってあるわけではないので、ここで合わせる。

- 体と頭は blank_face（目・口のない顔）。首の下の線（CUT_Y）で上下に分ける。頭は首の線を軸に左右へ傾けて見せる（傾きは「ずらし」: 線から
  離れるほど横へずれる。線の上でずれが 0 なので、体との継ぎ目が出ない）。
- 目の部品（開き・半目・閉じ・左・右）と口の部品（閉じ・小・中・大）は、master と eye_*・mouth_* の絵から、その部分の矩形だけを切り、
  縁を数 px かけて透明へ薄める（髪の房の違いが継ぎ目に見えないように）。切る前に、**矩形の周りの絵を blank_face に合わせて**位置を直す。
  全体で合わせると描き直しのずれが部品ごとに違い、実機でレインの目が左にずれたのと同じことになる。
- 表情（聞く・考える・驚く・困る・喜ぶ・笑う）は expression_sheet_v2・emotion_micro のセルから、眉・目の矩形と口の矩形を切る。
  セルは小さい（顔の幅 約 210px）ので、master の顔の周りへ相似変換（拡大＋平行移動）で合わせ、肌の色を master に合わせてから重ねる。
- 全部を CROP で切り、SCALE 倍に縮め（アルファ込み）、RGB565 の RLE にして pack_common.write_pack で書く。
"""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parent))
from pack_common import write_pack  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "assets/companions/kizuna/source"
OUT = ROOT / "assets/companions/kizuna/kizuna.pack"

SCALE = 0.33
CROP = (205, 0, 1245, 1086)    # 元の絵（1448×1086）から切る範囲。人物は x 214..1230
CUT_Y = 700                    # 体と頭の分け目（あごの下・チョーカーの上。元の絵の y）。頭はここを軸に傾く
NECK_X = 722                   # 傾きの軸の x（顔の中心。傾きは「ずらし」なので x は飾り）

# 矩形（元の絵の座標 x, y, 幅, 高さ）。blank_face との差・各状態の重ね合わせで確かめて決めた（見本: --preview の align-*.png）
EYE_RECT = (495, 350, 440, 220)
MOUTH_RECT = (580, 555, 260, 150)
CELL_MOUTH_RECT = (630, 565, 160, 105)   # 表情の口。セルは輪郭の形が違い、あごの脇の白い地が入るので、口の本体だけに絞る
FADE_ROWS = 44                     # 体の下端を黒へ溶かす高さ（時計の画面の px。0.5.5）。体の絵は y≈399 で水平に切れて下が黒い帯なので、切れ目が見えないようにする
FEATHER = 16                       # 矩形の縁を透明へ薄める幅（元の絵の px）

EYES = {"e-open": "master", "e-half": "eye_half", "e-closed": "eye_closed", "e-left": "eye_left", "e-right": "eye_right"}
MOUTHS = {"m-closed": "master", "m-small": "mouth_small", "m-mid": "mouth_medium", "m-wide": "mouth_wide"}
# 表情の名前 → (シート, セル（元のシート画像の座標 x0,y0,x1,y1）)。セルの切り出しは絵だけ（下の文字を除く）
SHEETS = {
    "x-listen": ("emotion_micro", (781, 153, 1016, 440)),     # 04 ATTENTIVE
    "x-think": ("emotion_micro", (22, 473, 272, 760)),        # 05 THINKING（手は矩形の外）
    "x-surprise": ("expression_sheet_v2", (537, 770, 768, 1043)),  # 09 SURPRISED
    "x-trouble": ("emotion_micro", (285, 1108 - 318, 521, 1090)),  # 10 SLIGHTLY SAD（下で上書き）
    "x-happy": ("emotion_micro", (533, 153, 769, 440)),       # 03 BRIGHTER SMILE
    "x-laugh": ("expression_sheet_v2", (37, 441, 268, 716)),  # 05 LAUGHING
}
SHEETS["x-trouble"] = ("emotion_micro", (285, 790, 521, 1077))   # 10 SLIGHTLY SAD


def load(rel):
    return Image.open(SRC / rel).convert("RGBA")


def flat(im, bg=(128, 128, 128)):
    b = Image.new("RGBA", im.size, bg + (255,))
    b.alpha_composite(im)
    return b.convert("RGB")


def shifted(im, dx, dy):
    """内容を (dx, dy) だけ動かす（外は透明）"""
    return im.transform(im.size, Image.AFFINE, (1, 0, -dx, 0, 1, -dy), resample=Image.BICUBIC)


def _phase(a, b):
    a = a - a.mean()
    b = b - b.mean()
    w = np.outer(np.hanning(a.shape[0]), np.hanning(a.shape[1]))
    f = np.fft.fft2(a * w) * np.conj(np.fft.fft2(b * w))
    r = np.fft.ifft2(f / (np.abs(f) + 1e-9)).real
    y, x = np.unravel_index(r.argmax(), r.shape)
    if y > r.shape[0] // 2:
        y -= r.shape[0]
    if x > r.shape[1] // 2:
        x -= r.shape[1]
    return int(x), int(y)


def local_shift(ref, img, rect, margin=110):
    """矩形の周りの窓（矩形の中は平らにして外す）で img を ref に合わせる移動量 (dx, dy)。符号は残差の小さい方で確かめる"""
    x, y, w, h = rect
    x0, y0, x1, y1 = x - margin, y - margin, x + w + margin, y + h + margin
    A = np.asarray(flat(ref).convert("L").crop((x0, y0, x1, y1)), dtype=np.float64).copy()
    B = np.asarray(flat(img).convert("L").crop((x0, y0, x1, y1)), dtype=np.float64).copy()
    hx0, hy0, hx1, hy1 = x - x0, y - y0, x - x0 + w, y - y0 + h
    A[hy0:hy1, hx0:hx1] = A.mean()
    B[hy0:hy1, hx0:hx1] = B.mean()
    sx, sy = _phase(A, B)
    best = None
    for sgn in (1, -1):
        dx, dy = sgn * sx, sgn * sy
        r = np.abs(np.roll(np.roll(B, dy, 0), dx, 1) - A)
        r[hy0:hy1, hx0:hx1] = 0
        m = r[margin // 2:-margin // 2, margin // 2:-margin // 2].mean()
        if best is None or m < best[0]:
            best = (m, dx, dy)
    return best[1], best[2]


def feather_mask(w, h, f=FEATHER):
    def ramp(n):
        r = np.minimum(np.arange(n) + 0.5, n - np.arange(n) - 0.5) / f
        r = np.clip(r, 0, 1)
        return r * r * (3 - 2 * r)   # smoothstep
    return np.outer(ramp(h), ramp(w))


def cut_part(img, rect):
    """img（元の絵と同じ大きさ）の矩形だけを残し、縁を透明へ薄めた RGBA（元の絵と同じ大きさ）"""
    x, y, w, h = rect
    out = Image.new("RGBA", img.size, (0, 0, 0, 0))
    part = np.asarray(img.crop((x, y, x + w, y + h)), dtype=np.float64).copy()
    part[..., 3] = part[..., 3] * feather_mask(w, h)
    out.paste(Image.fromarray(np.clip(part + 0.5, 0, 255).astype(np.uint8), "RGBA"), (x, y))
    return out


def grad(a):
    gy, gx = np.gradient(a)
    return np.hypot(gx, gy)


def fit_cell(master, cell, win=(480, 330, 980, 760)):
    """セル（RGB）を master の顔へ合わせる相似変換 (倍率 s, dx, dy)。輪郭の勾配どうしの相関が最大のもの。
    セルの点 p は master の s*p + (dx, dy) に来る"""
    W, H = master.size
    M = np.asarray(flat(master, (255, 255, 255)).convert("L"), dtype=np.float64)
    mask = np.zeros_like(M)
    mask[win[1]:win[3], win[0]:win[2]] = 1
    Mg = grad(M) * mask
    best = None
    for s in np.arange(2.8, 4.8, 0.05):
        c = cell.resize((int(cell.width * s), int(cell.height * s)), Image.BICUBIC).convert("L")
        C = np.zeros((H, W))
        ca = np.asarray(c, dtype=np.float64)
        C[:min(H, ca.shape[0]), :min(W, ca.shape[1])] = ca[:H, :W]
        Cg = grad(C)
        a, b = Mg - Mg.mean(), Cg - Cg.mean()
        f = np.fft.fft2(a) * np.conj(np.fft.fft2(b))
        r = np.fft.ifft2(f).real
        y, x = np.unravel_index(r.argmax(), r.shape)
        if y > H // 2:
            y -= H
        if x > W // 2:
            x -= W
        cs = np.roll(np.roll(Cg, y, 0), x, 1) * mask
        v = (Mg * cs).sum() / np.sqrt((Mg ** 2).sum() * (cs ** 2).sum() + 1e-9)
        if best is None or v > best[0]:
            best = (v, float(s), int(x), int(y))
    return best


def skin_median(rgb, rect):
    x, y, w, h = rect
    a = np.asarray(rgb.crop((x, y, x + w, y + h)), dtype=np.float64).reshape(-1, 3)
    m = (a[:, 0] > 190) & (a[:, 1] > 140) & (a[:, 2] > 110) & (a[:, 0] - a[:, 2] > 25)
    return np.median(a[m], axis=0) if m.any() else np.array([255.0, 255.0, 255.0])


def canvas_rgb(im):
    b = Image.new("RGB", im.size, (255, 255, 255))
    b.paste(im.convert("RGB"))
    return b


def lm_shift(ref, img, rect, thr, lim=24):
    """矩形の中の暗い画素（輝度 thr 未満）の重心を ref に揃える移動量 (dx, dy)。±lim に収める"""
    x, y, w, h = rect

    def cen(im):
        a = np.asarray(im.crop((x, y, x + w, y + h)).convert("L"), dtype=np.float64)
        ys, xs = np.nonzero(a < thr)
        return (xs.mean(), ys.mean()) if len(xs) else (w / 2, h / 2)

    (rx, ry), (ix, iy) = cen(ref), cen(img)
    return int(np.clip(round(rx - ix), -lim, lim)), int(np.clip(round(ry - iy), -lim, lim))


def cell_part(master_flat, master, name, log):
    sheet, box = SHEETS[name]
    cell = Image.open(SRC / "sheets" / f"{sheet}.png").convert("RGB").crop(box)
    v, s, dx, dy = fit_cell(master, cell)
    log.append(f"  {name:11s} {sheet}{box} 倍率 {s:.2f} 移動 ({dx},{dy}) 相関 {v:.3f}")
    big = cell.resize((round(cell.width * s), round(cell.height * s)), Image.BICUBIC).filter(ImageFilter.UnsharpMask(2, 60, 3))
    canvas = Image.new("RGB", master.size, (255, 255, 255))
    canvas.paste(big, (dx, dy))
    # 肌の色を master に合わせる（頬〜鼻の下の肌の中央値の比）
    probe = (560, 560, 300, 120)
    k = skin_median(master_flat, probe) / np.maximum(skin_median(canvas, probe), 1)
    arr = np.clip(np.asarray(canvas, dtype=np.float64) * k, 0, 255).astype(np.uint8)
    out = Image.fromarray(arr, "RGB").convert("RGBA")
    # 目と口をそれぞれ master の位置へ寄せる（0.5.5）。セルは顔の輪郭が違い、全体の相似変換だけでは目・口が master の位置から数 px ずれる
    # （待機→聞くで目と口が跳ねて見えた）。暗い画素の重心を master の待機の顔と揃える。開いた口（笑う・喜ぶ・驚く）は重心が別物なので、口は寄せない（驚くは横だけ）
    ey = lm_shift(master_flat, canvas_rgb(out), EYE_RECT, 70) if name != "x-laugh" else (0, 0)
    my = lm_shift(master_flat, canvas_rgb(out), CELL_MOUTH_RECT, 175)
    if name in ("x-happy", "x-laugh"):
        my = (0, 0)   # 口が開いていて重心が別物。寄せない
    elif name == "x-surprise":
        my = (my[0], 0)
    log.append(f"  {name:11s} 目の寄せ {ey} 口の寄せ {my}（元の絵の px）")
    res = cut_part(shifted(out, *ey), EYE_RECT)   # 眉・目と口の 2 つの矩形を 1 つの部品にまとめる（間は透明）
    res.alpha_composite(cut_part(shifted(out, *my), CELL_MOUTH_RECT))
    return res


def fade_bottom(im, rows):
    """体の絵の下端 rows 行（元の絵の px）のアルファを下ほど薄くする（smoothstep。いちばん下で 0）。束を作る段で絵に焼き込むので、
    描画の重さは増えない。描くとき下は黒（背景）と混ざるので、黒へ溶ける"""
    if rows <= 0:
        return
    y1 = CROP[3]
    a = np.asarray(im, dtype=np.float64).copy()
    for y in range(y1 - rows, y1):
        t = (y1 - y - 0.5) / rows   # 1 → 0（上から下）
        a[y, :, 3] *= t * t * (3 - 2 * t)
    im.paste(Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8), "RGBA"))


def build(preview=None):
    log = []
    master = load("variants/master.png")
    blank = load("variants/blank_face.png")
    master_flat = flat(master, (255, 255, 255))
    W, H = blank.size
    parts = {}
    # 体と頭
    clear = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    head, body = blank.copy(), blank.copy()
    head.paste(clear.crop((0, CUT_Y, W, H)), (0, CUT_Y))
    body.paste(clear.crop((0, 0, W, CUT_Y)), (0, 0))
    parts["body"], parts["head"] = body, head
    fade_bottom(body, round(FADE_ROWS / SCALE))
    # 目・口: 矩形の周りを blank_face に合わせてから切る
    for table, rect in ((EYES, EYE_RECT), (MOUTHS, MOUTH_RECT)):
        for pname, src in table.items():
            im = load(f"variants/{src}.png")
            dx, dy = local_shift(blank, im, rect)
            log.append(f"  {pname:11s} {src:13s} 位置合わせ ({dx},{dy}) px（元の絵）")
            parts[pname] = cut_part(shifted(im, dx, dy), rect)
    for name in SHEETS:
        parts[name] = cell_part(master_flat, master, name, log)
    # 切って縮める
    x0, y0, x1, y1 = CROP
    size = (round((x1 - x0) * SCALE), round((y1 - y0) * SCALE))
    items = []
    for name, im in parts.items():
        c = im.crop(CROP).convert("RGBa").resize(size, Image.LANCZOS).convert("RGBA")
        items.append((name, c))
    neck = (round((NECK_X - x0) * SCALE), round((CUT_Y - y0) * SCALE))
    n = write_pack(OUT, b"KZP1", SCALE, items, neck)
    print("\n".join(log))
    if preview:
        write_preview(Path(preview), master, blank, parts)
    return n


def comp(layers, size):
    out = Image.new("RGBA", size, (128, 128, 128, 255))
    for l in layers:
        out.alpha_composite(l)
    return out.convert("RGB")


def write_preview(d, master, blank, parts):
    """位置合わせの見本: 部品を blank_face に重ねた顔と master を並べる（左 master・中 重ねた絵・右 差の強調）と、状態ごとの重ね"""
    d.mkdir(parents=True, exist_ok=True)
    face = (380, 250, 1080, 780)
    base = [parts["body"], parts["head"]]
    m = flat(master)
    sets = {
        "idle": ["e-open", "m-closed"],
        "half": ["e-half", "m-closed"],
        "closed": ["e-closed", "m-closed"],
        "left": ["e-left", "m-closed"],
        "right": ["e-right", "m-closed"],
        "small": ["e-open", "m-small"],
        "mid": ["e-open", "m-mid"],
        "wide": ["e-open", "m-wide"],
    }
    for k in ("x-listen", "x-think", "x-surprise", "x-trouble", "x-happy", "x-laugh"):
        sets[k] = [k]
    tiles = []
    for name, ls in sets.items():
        c = comp(base + [parts[p] for p in ls], blank.size)
        tiles.append(c.crop(face))
        if name == "idle":
            # master と並べる（位置合わせの確認の本命）
            a = m.crop(face)
            diff = Image.fromarray(np.clip(np.abs(np.asarray(a, dtype=np.int16) - np.asarray(c.crop(face), dtype=np.int16)) * 3, 0, 255).astype(np.uint8))
            row = Image.new("RGB", (face[2] - face[0], (face[3] - face[1]) * 3 // 1))
            w, h = face[2] - face[0], face[3] - face[1]
            sheet = Image.new("RGB", (w * 3, h))
            sheet.paste(a, (0, 0))
            sheet.paste(c.crop(face), (w, 0))
            sheet.paste(diff, (2 * w, 0))
            sheet.save(d / "align-idle-vs-master.png")
    w, h = tiles[0].size
    cols = 4
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new("RGB", (w * cols, h * rows))
    for i, t in enumerate(tiles):
        sheet.paste(t, ((i % cols) * w, (i // cols) * h))
    sheet.save(d / "align-parts.png")
    print("見本:", d)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview", help="位置合わせの見本の出力先")
    ap.add_argument("--fade", type=int, help="体の下端を溶かす高さ（画面の px）。既定は FADE_ROWS")
    ap.add_argument("--out", help="束の出力先（比較用。既定はリポジトリの kizuna.pack）")
    a = ap.parse_args()
    if a.fade is not None:
        FADE_ROWS = a.fade
    if a.out:
        OUT = Path(a.out)
    sys.exit(0 if build(a.preview) else 1)
