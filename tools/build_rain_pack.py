#!/usr/bin/env python3
"""レインの素材（assets/companions/rain/bust）を、時計に埋め込む 1 つの束 rain.pack にする。

使い方: python tools/build_rain_pack.py   （Pillow が要る。ビルドの前に 1 回。できた束はリポジトリに入れてある）

- 466 角の絵を SCALE 倍に縮め（アルファ込みの縮小）、全部品の外接の矩形 O を原点にそろえる。
- 部品ごとに絵のある範囲だけを切り、RGB565 の RLE にする（透明の連続・不透明の連続・半透明の点の 3 種）。
- 束の形（リトルエンディアン）:
    ヘッダ  "RNP1" u16 数 u16 SCALE*1000 u16 O 幅 u16 O 高 u16 首の中心 x u16 首の中心 y（O 基準・縮小後）
    索引    数 × { char name[16]; i16 x,y; u16 w,h; u32 offset,len }  （x,y は O 基準。offset は束の先頭から）
    本体    部品の RLE
- RLE の 1 トークン: 上位 2 ビットが種類、下位 6 ビットが長さ（0 なら次の 1 バイトが長さ 1..255 の追加で 64+）
    00 透明が長さ個 / 01 不透明が長さ個（RGB565 LE × 長さ）/ 10 半透明が長さ個（RGB565 LE + アルファ × 長さ）
"""
import struct
import sys
from pathlib import Path

from PIL import Image

SCALE = 0.93
ALPHA_ZERO = 8        # これ未満は透明
ALPHA_FULL = 247      # これ以上は不透明
KEY = 0xF81F          # 頭を回すときの抜き色。絵の色がこれと同じなら 1 つずらす
ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "assets/companions/rain/bust"
OUT = ROOT / "assets/companions/rain/rain.pack"
NECK = (236, 322)     # README の首の回転の中心（元の 466 角の座標）

FRAMES = {"f-listen": "04-listen", "f-think": "05-think", "f-happy": "08-happy", "f-notify": "10-notify"}


# 左右を向く頭に載せる目・眉・口。README の表（元の 466 角の座標）。(切り出しの中心 x,y・幅・高さ) → 左向き/右向きの (中心 x,y・横倍率)
TURN_BOXES = {
    "e0": ((198, 251, 64, 48), {"L": (163, 251, 0.76), "R": (222, 253, 0.96)}),
    "e1": ((281, 252, 64, 48), {"L": (243, 253, 0.94), "R": (302, 253, 0.73)}),
    "b0": ((211, 224, 40, 24), {"L": (160, 231, 0.72), "R": (237, 224, 1.00)}),
    "b1": ((309, 233, 40, 24), {"L": (242, 224, 1.10), "R": (313, 243, 0.58)}),
    "m": ((242, 291, 64, 40), {"L": (198, 290, 0.90), "R": (269, 290, 0.90)}),
}
# 表情の名前 → (目, 眉, 口)。左右の頭には、この組だけ作る（聞き取り中の「listen」・困り顔の「trbl」）
TURN_EXPRS = {"listen": ("eyes-listen", "brows-curious", "mouth-neutral"), "trbl": ("eyes-troubled", "brows-worried", "mouth-worried")}


def turned_piece(src_png, key, d):
    """正面の部品から、決められた箱を切り出して横に縮め、向きに合う場所へ置いた 466 角の絵を返す"""
    (cx, cy, w, h), dst = TURN_BOXES[key]
    tcx, tcy, sx = dst[d]
    full = Image.open(src_png).convert("RGBA")
    crop = full.crop((cx - w // 2, cy - h // 2, cx - w // 2 + w, cy - h // 2 + h))
    nw = max(1, round(w * sx))
    crop = crop.convert("RGBa").resize((nw, h), Image.LANCZOS).convert("RGBA")
    out = Image.new("RGBA", (466, 466), (0, 0, 0, 0))
    out.paste(crop, (round(tcx - nw / 2), round(tcy - h / 2)))
    return out


# 正面の頭に重ねる部品の横ずれの補正（元の 466 角の px。右が正）。素材の目と口は、顔の輪郭（耳の中心・頬の幅の中心 約 253）に対し
# 目の中心 239.5・口 241.5 と左に寄っていて、実機でも「目が左にずれる」と見えた。顔の中心へ寄せる（眉はもともと右寄りなので少しだけ）。
# 左右を向く頭の部品は README の表の座標で置くので、この補正は掛けない。
FACE_SHIFT = {"eyes-": 14, "mouth-": 14, "brows-": 6}


def shifted(path):
    im = Image.open(path).convert("RGBA")
    dx = next((v for k, v in FACE_SHIFT.items() if Path(path).stem.startswith(k)), 0)
    if not dx:
        return im
    out = Image.new("RGBA", im.size, (0, 0, 0, 0))
    out.paste(im, (dx, 0))
    return out


def load_scaled(path):
    im = path if isinstance(path, Image.Image) else Image.open(path).convert("RGBA")
    n = round(466 * SCALE)
    return im.convert("RGBa").resize((n, n), Image.LANCZOS).convert("RGBA")


def opaque_bbox(im):
    return im.getchannel("A").point(lambda v: 255 if v >= ALPHA_ZERO else 0).getbbox()


def rgb565(r, g, b):
    v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
    return v - 1 if v == KEY else v


def rle(im):
    w, h = im.size
    raw = im.tobytes()
    px = [tuple(raw[i:i + 4]) for i in range(0, len(raw), 4)]
    toks = bytearray()

    def head(kind, n):
        if n < 64:
            return bytes([(kind << 6) | n])
        return bytes([kind << 6, n - 64])

    kinds = []
    for r, g, b, a in px:
        if a < ALPHA_ZERO:
            kinds.append((0, 0))
        elif a >= ALPHA_FULL:
            kinds.append((1, rgb565(r, g, b)))
        else:
            kinds.append((2, (rgb565(r, g, b), a)))
    i, n = 0, len(kinds)
    while i < n:
        k = kinds[i][0]
        j = i
        cap = 64 + 255 - 1
        while j < n and kinds[j][0] == k and j - i < cap:
            j += 1
        run = j - i
        toks += head(k, run) if k else head(0, run)
        if k == 1:
            for t in range(i, j):
                toks += struct.pack("<H", kinds[t][1])
        elif k == 2:
            for t in range(i, j):
                c, a = kinds[t][1]
                toks += struct.pack("<HB", c, a)
        i = j
    return bytes(toks)


def main():
    items = []  # (name, scaled image)
    for p in sorted((SRC / "parts").glob("*.png")):
        items.append((p.stem, load_scaled(shifted(p))))
    for ename, (eyes, brows, mouth) in TURN_EXPRS.items():
        for d in "LR":
            for key, part in (("e0", eyes), ("e1", eyes), ("b0", brows), ("b1", brows), ("m", mouth)):
                im = turned_piece(SRC / "parts" / f"{part}.png", key, d)
                items.append((f"{d}{key}-{ename}", load_scaled(im)))
    for name, stem in FRAMES.items():
        items.append((name, load_scaled(SRC / f"{stem}.png")))
    boxes = [opaque_bbox(im) for _, im in items]
    ox0 = min(b[0] for b in boxes)
    oy0 = min(b[1] for b in boxes)
    ox1 = max(b[2] for b in boxes)
    oy1 = max(b[3] for b in boxes)
    ow, oh = ox1 - ox0, oy1 - oy0
    neck = (round(NECK[0] * SCALE) - ox0, round(NECK[1] * SCALE) - oy0)
    entries, blobs, off = [], [], 0
    for (name, im), b in zip(items, boxes):
        crop = im.crop(b)
        data = rle(crop)
        entries.append((name, b[0] - ox0, b[1] - oy0, crop.size[0], crop.size[1], off, len(data)))
        blobs.append(data)
        off += len(data)
    base = 16 + 32 * len(entries)
    out = bytearray(b"RNP1" + struct.pack("<6H", len(entries), round(SCALE * 1000), ow, oh, neck[0], neck[1]))
    assert len(out) == 16
    for name, x, y, w, h, o, ln in entries:
        out += struct.pack("<16shhHHII", name.encode(), x, y, w, h, base + o, ln)
    for d in blobs:
        out += d
    OUT.write_bytes(bytes(out))
    print(f"scale={SCALE} O={ow}x{oh} neck={neck} parts={len(entries)} pack={len(out)} bytes")
    for name, x, y, w, h, o, ln in entries:
        print(f"  {name:18s} {w:3d}x{h:3d} @({x},{y}) rle={ln}")


if __name__ == "__main__":
    sys.exit(main())
