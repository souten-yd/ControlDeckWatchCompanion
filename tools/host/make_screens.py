#!/usr/bin/env python3
"""rain_preview（核を PC でビルドした物）で状態ごとの絵を作り、輪・飾り・足元の言葉を Pillow で重ねて見本の PNG にする。
使い方: make_screens.py <rain_preview> <rain.pack> <出力ディレクトリ>"""
import math
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

prev, pack, out = sys.argv[1], sys.argv[2], Path(sys.argv[3])
KZ = Path(pack).read_bytes()[:4] == b"KZP1"
import os
EDGE = os.environ.get("KZ_EDGE", "")   # 比較用: "line" なら体の下の切れ目にオレンジの線（src/main.cpp の drawEdgeLine と同じ）
GAZE = {"18-待機_左を見る": -1, "19-待機_右を見る": 1}
out.mkdir(parents=True, exist_ok=True)
FONT = next(p for p in ["/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc"] if Path(p).exists())
F24, F20, F16 = (ImageFont.truetype(FONT, n) for n in (24, 20, 16))
ACC, WARN, ERR, OK, DIM, THINK = (0, 255, 255), (255, 165, 0), (255, 0, 0), (0, 255, 0), (123, 125, 123), (180, 180, 255)

# (ファイル名, 状態, ms, 口, まばたき, 輪, タイトル, 色, 補足)
SC = [
    ("01-待機", "idle", 1000, 0, 0, "dim", "ボタンを押して話す", ACC, "接続中"),
    ("02-待機まばたき", "idle", 1000, 0, 1, "dim", "ボタンを押して話す", ACC, "接続中"),
    ("03-聞いている", "rec", 1000, 0, 0, "rec", "聞いています", ACC, "3.2 秒（離すと送ります）"),
    ("04-認識中", "asr", 700, 0, 0, "asr", "聞き取っています", ACC, ""),
    ("05-認識中_右", "asr", 2100, 0, 0, "asr", "聞き取っています", ACC, ""),
    ("06-考え中_傾け", "think", 1500, 0, 0, "think", "考えています…", THINK, "4 秒"),
    ("07-考え中_あごに手", "think", 6000, 0, 0, "think", "考えています…", THINK, "9 秒"),
    ("08-話し中_閉", "speak", 1000, 0.0, 0, "speak", "さっきの件ですが、", (255, 255, 255), ""),
    ("09-話し中_小", "speak", 1400, 0.3, 0, "speak", "さっきの件ですが、", (255, 255, 255), ""),
    ("10-話し中_大", "speak", 1800, 0.8, 0, "speak", "さっきの件ですが、", (255, 255, 255), ""),
    ("11-承認待ち", "approve", 900, 0, 0, "full-warn", "承認が要ります", WARN, ""),
    ("12-エラー", "error", 1500, 0, 0, "full-err", "うまくいきませんでした", ERR, "Wi-Fi につながりません"),
    ("13-眠る", "sleep", 1500, 0, 0, "dim", "ボタンを押して話す", ACC, "接続中"),
    ("14-結果があります", "notify", 1500, 0, 0, "full-warn", "結果あり・タップで読む", WARN, "接続中"),
    ("16-長い文_エラー", "error", 1500, 0, 0, "full-err", "うまくいきませんでした（時間切れです）", ERR, "Wi-Fi につながりません・もう一度お試しください"),
    ("18-待機_左を見る", "idle", 1000, 0, 0, "dim", "ボタンを押して話す", ACC, "接続中"),   # kizuna だけ（目の動き）
    ("19-待機_右を見る", "idle", 1000, 0, 0, "dim", "ボタンを押して話す", ACC, "接続中"),
    ("20-話し中_中", "speak", 1600, 0.5, 0, "speak", "さっきの件ですが、", (255, 255, 255), ""),   # kizuna は口が 4 段
    ("17-長い文_結果", "notify", 1500, 0, 0, "full-warn", "結果あり・タップで読む", WARN, "つながりません  仕事 12"),
    # 字幕（0.5.4）: 1 区切りが 2 行に収まらないとき、再生の進みで 2 行ずつ送る。title が (REPLY, ページ) の行
    ("21-字幕_1ページ目", "speak", 1400, 0.5, 0, "speak", ("R", 0), (255, 255, 255), ""),
    ("22-字幕_2ページ目", "speak", 1800, 0.3, 0, "speak", ("R", 1), (255, 255, 255), ""),
    ("24-字幕_ニュース_相棒なし", "plain", 0, 0, 0, "none", ("N", 0), (255, 255, 255), ""),
    ("25-字幕_ニュース_相棒なし2", "plain", 0, 0, 0, "none", ("N", 1), (255, 255, 255), ""),
    ("15-喜ぶ", "happy", 800, 0, 0, "full-ok", "答えが来ました", (255, 255, 255), "読み上げの用意中"),
]


REPLY = "さっきの件ですが、来週の定例会議は水曜の午後三時に決まりました。会議室は二階の大きい部屋です。"   # 返事の 1 区切り（字幕の見本）
NEWS = "半導体大手が新しい省電力チップを発表し、来年の前半から出荷を始める予定だと明らかにした。"


def chord(y, h):
    """丸い画面の中で、高さ h の文字の帯（中心 y）が収まる幅（src/main.cpp の capChord と同じ式）"""
    dy, r = abs(y - 233) + h / 2.0, 233 - 8
    return 0 if dy >= r else int(2.0 * math.sqrt(r * r - dy * dy)) - 6


def subtitle_pages(d, text, font, maxw1, maxw2):
    """src/main.cpp の buildSubtitle と同じ折り返し（字ごと・句読点は行頭に来ない）。2 行 1 組のページと文字数の目盛りを返す"""
    hang = set("、。，．！？」』）,.!?)")
    lines, cur = [], ""
    for ch in text:
        if cur and d.textlength(cur + ch, font=font) > (maxw2 if len(lines) % 2 else maxw1) and ch not in hang:
            lines.append(cur)
            cur = ""
        if not cur and ch == " ":
            continue
        cur += ch
    if cur:
        lines.append(cur)
    pages = [lines[i:i + 2] for i in range(0, len(lines), 2)]
    return pages


def fit(d, text, font, maxw):
    if d.textlength(text, font=font) <= maxw:
        return text
    while len(text) > 1 and d.textlength(text + "…", font=font) > maxw:
        text = text[:-1]
    return text + "…"


TITLE_Y, SUB_Y = 408, 434
EDGE_Y, EDGE_H, EDGE_COL = 399, 3, (255, 110, 0)


def arc(d, a0, a1, col):
    d.arc((1, 1, 464, 464), a0, a1, fill=col, width=5)


def compose(row):
    name, st, ms, op, bl, ring, title, color, sub = row
    ppm = out / f"_{name}.ppm"
    if st == "plain":
        im = Image.new("RGB", (466, 466), (0, 0, 0))
    else:
        subprocess.run([prev, pack, st, str(ms), str(op), str(bl), str(ppm), str(GAZE.get(name, 0))], check=True)
        im = Image.open(ppm).convert("RGB")
        ppm.unlink()
    d = ImageDraw.Draw(im)
    if KZ and st != "plain" and "line" in EDGE:
        half = chord(EDGE_Y, EDGE_H) // 2
        d.rectangle((233 - half, EDGE_Y - EDGE_H // 2, 233 + half, EDGE_Y - EDGE_H // 2 + EDGE_H - 1), fill=EDGE_COL)
    arc(d, 0, 360, (33, 33, 33))
    if ring == "rec":
        arc(d, 270, 270 + 360 * 3.2 / 20, ACC)
        for k in range(3):
            r = 170 + k * 14
            d.arc((233 - r, 200 - r, 233 + r, 200 + r), 160, 200, fill=ACC, width=4)
            d.arc((233 - r, 200 - r, 233 + r, 200 + r), -20, 20, fill=ACC, width=4)
    elif ring == "asr":
        for k in range(12):
            a = (ms // 6) % 360 + k * 30
            arc(d, a, a + 12, ACC)
    elif ring == "think":
        for k in range(3):
            a = (ms // 5) % 360 + k * 120
            arc(d, a, a + 60, THINK)
    elif ring == "speak":
        arc(d, 270, 270 + 360 * 0.4, ACC)
    elif ring.startswith("full"):
        arc(d, 0, 360, {"full-warn": WARN, "full-err": ERR, "full-ok": OK}[ring])
    if st == "approve":
        d.rounded_rectangle((366, 84, 378, 120), 5, fill=WARN)
        d.ellipse((365, 129, 379, 143), fill=WARN)
    if st == "error":
        d.ellipse((88, 142, 104, 158), fill=(90, 190, 255))
        d.polygon([(96, 128), (89, 146), (103, 146)], fill=(90, 190, 255))
    if st == "sleep":
        d.text((352, 118), "z", fill=DIM, font=F24, anchor="mm")
        d.text((376, 92), "z", fill=DIM, font=F16, anchor="mm")
    if isinstance(title, tuple):   # 字幕
        kind, pg = title
        if st == "plain":
            F28 = ImageFont.truetype(FONT, 24)
            pages = subtitle_pages(d, NEWS, F28, chord(233 - 14, 24) - 8, chord(233 + 22, 24) - 8)
            d.text((233, 233 - 64), "読み上げ中", fill=ACC, font=F20, anchor="mm")
            for n, l in enumerate(pages[min(pg, len(pages) - 1)]):
                d.text((233, 233 - 14 + 36 * n), fit(d, l, F28, chord(233 - 14 + 36 * n, 24)), fill=color, font=F28, anchor="mm")
            d.ellipse((0, 0, 465, 465), outline=(33, 33, 33), width=5)
        else:
            pages = subtitle_pages(d, REPLY, F16, chord(407, 16) - 4, chord(431, 16) - 4)
            for n, l in enumerate(pages[min(pg, len(pages) - 1)]):
                d.text((233, 407 + 24 * n), fit(d, l, F16, chord(407 + 24 * n, 16)), fill=color, font=F16, anchor="mm")
        title = ""
    tf, th = F24, 24
    for f, h in ((F24, 24), (F20, 20)):   # 入らなければ 24→20→16 と小さく（実機の drawCaption と同じ）
        tf, th = f, h
        if d.textlength(title, font=f) <= chord(TITLE_Y, h):
            break
    else:
        tf, th = F16, 16
    if title:
        d.text((233, TITLE_Y), fit(d, title, tf, chord(TITLE_Y, th)), fill=color, font=tf, anchor="mm")
    if sub:
        d.text((233, SUB_Y), fit(d, sub, F16, chord(SUB_Y, 16)), fill=DIM, font=F16, anchor="mm")
    mask = Image.new("L", im.size, 0)
    ImageDraw.Draw(mask).ellipse((0, 0, 465, 465), fill=255)
    bg = Image.new("RGB", im.size, (40, 40, 40))
    bg.paste(im, (0, 0), mask)
    bg.save(out / f"{name}.png")
    return bg


tiles = [compose(r) for r in SC if KZ or r[0] not in ("18-待機_左を見る", "19-待機_右を見る", "20-話し中_中")]
cols = 5
rows = math.ceil(len(tiles) / cols)
sheet = Image.new("RGB", (cols * 466, rows * 466), (40, 40, 40))
for i, t in enumerate(tiles):
    sheet.paste(t, ((i % cols) * 466, (i // cols) * 466))
sheet.save(out / "00-一覧.png")
print(len(tiles), "枚")
