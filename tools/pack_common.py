"""相棒の絵の束（レイン用 build_rain_pack.py・kizuna 用 build_kizuna_pack.py）に共通の部分。
RGB565＋アルファの RLE と、束（索引つき 1 ファイル）の書き出し。束の形はどちらも同じで、先頭の 4 文字（RNP1 / KZP1）だけが違う。

束の形（リトルエンディアン）:
    ヘッダ  magic(4) u16 数 u16 SCALE*1000 u16 O 幅 u16 O 高 u16 首の中心 x u16 首の中心 y（O 基準・縮小後）
    索引    数 × { char name[16]; i16 x,y; u16 w,h; u32 offset,len }  （x,y は O 基準。offset は束の先頭から）
    本体    部品の RLE
RLE の 1 トークン: 上位 2 ビットが種類、下位 6 ビットが長さ（0 なら次の 1 バイトが長さ 1..255 の追加で 64+）
    00 透明が長さ個 / 01 不透明が長さ個（RGB565 LE × 長さ）/ 10 半透明が長さ個（RGB565 LE + アルファ × 長さ）
"""
import struct

ALPHA_ZERO = 8        # これ未満は透明
ALPHA_FULL = 247      # これ以上は不透明
KEY = 0xF81F          # 頭を回す・傾けるときの抜き色。絵の色がこれと同じなら 1 つずらす


def opaque_bbox(im):
    return im.getchannel("A").point(lambda v: 255 if v >= ALPHA_ZERO else 0).getbbox()


def rgb565(r, g, b):
    v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
    return v - 1 if v == KEY else v


def rle(im, levels=None):
    """levels: 色の段数（None なら 565 のまま）。小さくすると RLE の連続が伸びて束が縮む"""
    raw = im.tobytes()
    kinds = []
    for i in range(0, len(raw), 4):
        r, g, b, a = raw[i], raw[i + 1], raw[i + 2], raw[i + 3]
        if a < ALPHA_ZERO:
            kinds.append((0, 0))
        elif a >= ALPHA_FULL:
            kinds.append((1, rgb565(r, g, b)))
        else:
            kinds.append((2, (rgb565(r, g, b), a)))
    toks = bytearray()

    def head(kind, n):
        return bytes([(kind << 6) | n]) if n < 64 else bytes([kind << 6, n - 64])

    i, n = 0, len(kinds)
    while i < n:
        k = kinds[i][0]
        j = i
        cap = 64 + 255 - 1
        while j < n and kinds[j][0] == k and j - i < cap:
            j += 1
        toks += head(k, j - i)
        if k == 1:
            for t in range(i, j):
                toks += struct.pack("<H", kinds[t][1])
        elif k == 2:
            for t in range(i, j):
                c, a = kinds[t][1]
                toks += struct.pack("<HB", c, a)
        i = j
    return bytes(toks)


def write_pack(path, magic, scale, items, neck):
    """items: [(name, 縮小後の RGBA 画像)]。neck: 首（傾きの軸）の位置（縮小後の画像の座標）。
    全部品の外接の矩形 O を原点にそろえ、部品ごとに絵のある範囲だけを切って RLE にして書く。"""
    boxes = [opaque_bbox(im) for _, im in items]
    ox0, oy0 = min(b[0] for b in boxes), min(b[1] for b in boxes)
    ox1, oy1 = max(b[2] for b in boxes), max(b[3] for b in boxes)
    ow, oh = ox1 - ox0, oy1 - oy0
    nk = (neck[0] - ox0, neck[1] - oy0)
    entries, blobs, off = [], [], 0
    for (name, im), b in zip(items, boxes):
        crop = im.crop(b)
        data = rle(crop)
        entries.append((name, b[0] - ox0, b[1] - oy0, crop.size[0], crop.size[1], off, len(data)))
        blobs.append(data)
        off += len(data)
    base = 16 + 32 * len(entries)
    out = bytearray(magic + struct.pack("<6H", len(entries), round(scale * 1000), ow, oh, nk[0], nk[1]))
    assert len(out) == 16
    for name, x, y, w, h, o, ln in entries:
        out += struct.pack("<16shhHHII", name.encode(), x, y, w, h, base + o, ln)
    for d in blobs:
        out += d
    path.write_bytes(bytes(out))
    print(f"scale={scale} O={ow}x{oh} neck={nk} parts={len(entries)} pack={len(out)} bytes")
    for name, x, y, w, h, o, ln in entries:
        print(f"  {name:18s} {w:3d}x{h:3d} @({x},{y}) rle={ln}")
    return len(out)
