// 相棒「レイン」の核（Arduino にも M5 にも頼らない純粋な C++。PC でも同じ物をビルドして見本の絵を作る: tools/host/）。
// 束（assets/companions/rain/rain.pack）の読み取り・RLE の描き込み・状態ごとの姿勢（どの部品を重ねるか・首の角度）を決める。
#pragma once
#include <initializer_list>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

namespace raincore {

constexpr int MAX_PARTS = 64;
constexpr uint16_t KEY = 0xF81F;   // 頭のスプライトの抜き色（束の作り手が絵の色をずらしてある）

struct Part {
  char name[17];
  int16_t x, y;       // 束の原点 O（全部品の外接の矩形）からの位置
  uint16_t w, h;
  const uint8_t *rle;
  uint32_t len;
};

struct Pack {
  Part parts[MAX_PARTS];
  int count = 0;
  int scale1000 = 0, ow = 0, oh = 0, neckX = 0, neckY = 0;   // neck: 首の回転の中心（O 基準）
  int headX = 0, headY = 0, headW = 0, headH = 0;             // 3 つの頭の外接（O 基準）。頭のスプライトの範囲
};

inline uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
inline uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

inline const Part *find(const Pack &k, const char *name) {
  for (int i = 0; i < k.count; i++)
    if (strcmp(k.parts[i].name, name) == 0) return &k.parts[i];
  return nullptr;
}

inline bool parse(Pack &k, const uint8_t *b, size_t n) {
  if (n < 16 || memcmp(b, "RNP1", 4) != 0) return false;
  int cnt = rd16(b + 4);
  if (cnt <= 0 || cnt > MAX_PARTS || n < (size_t)(16 + 32 * cnt)) return false;
  k.count = cnt;
  k.scale1000 = rd16(b + 6);
  k.ow = rd16(b + 8);
  k.oh = rd16(b + 10);
  k.neckX = rd16(b + 12);
  k.neckY = rd16(b + 14);
  for (int i = 0; i < cnt; i++) {
    const uint8_t *e = b + 16 + 32 * i;
    Part &p = k.parts[i];
    memcpy(p.name, e, 16);
    p.name[16] = 0;
    p.x = (int16_t)rd16(e + 16);
    p.y = (int16_t)rd16(e + 18);
    p.w = rd16(e + 20);
    p.h = rd16(e + 22);
    uint32_t off = rd32(e + 24), len = rd32(e + 28);
    if ((size_t)off + len > n) return false;
    p.rle = b + off;
    p.len = len;
  }
  const char *heads[3] = {"head-front", "head-left", "head-right"};
  int x0 = 9999, y0 = 9999, x1 = -1, y1 = -1;
  for (auto h : heads) {
    const Part *p = find(k, h);
    if (!p) return false;
    if (p->x < x0) x0 = p->x;
    if (p->y < y0) y0 = p->y;
    if (p->x + p->w > x1) x1 = p->x + p->w;
    if (p->y + p->h > y1) y1 = p->y + p->h;
  }
  k.headX = x0;
  k.headY = y0;
  k.headW = x1 - x0;
  k.headH = y1 - y0;
  return true;
}

// 16 ビットのスプライトの生のバッファ。M5GFX の 16 ビットは上位バイトが先（swap565）なので、書くときに入れ替える
struct Surf {
  uint16_t *px;
  int w, h;
};

inline uint16_t sw(uint16_t v) { return (uint16_t)((v >> 8) | (v << 8)); }

inline uint16_t mix565(uint16_t d, uint16_t s, int a) {
  a += a >> 7;   // 0..256
  int dr = d >> 11, dg = (d >> 5) & 63, db = d & 31;
  int sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
  dr += ((sr - dr) * a) >> 8;
  dg += ((sg - dg) * a) >> 8;
  db += ((sb - db) * a) >> 8;
  return (uint16_t)((dr << 11) | (dg << 5) | db);
}

// 部品を (ox, oy) に重ねる。keyed なら、下が抜き色の所へ半透明を重ねるときは黒（待ち受けの背景）と混ぜる
inline void blit(const Surf &s, const Part &p, int ox, int oy, bool keyed = false) {
  const uint8_t *d = p.rle, *end = p.rle + p.len;
  int x = 0, y = 0;
  const int pw = p.w;
  while (d < end) {
    uint8_t tok = *d++;
    int kind = tok >> 6, n = tok & 63;
    if (n == 0) n = 64 + *d++;
    while (n > 0) {
      int seg = pw - x;
      if (seg > n) seg = n;
      int yy = oy + y;
      bool rowOk = yy >= 0 && yy < s.h;
      if (kind == 0) {
        // 透明は何もしない
      } else {
        for (int i = 0; i < seg; i++) {
          int xx = ox + x + i;
          uint16_t c = rd16(d);
          uint8_t a = 255;
          if (kind == 1) d += 2;
          else {
            a = d[2];
            d += 3;
          }
          if (!rowOk || xx < 0 || xx >= s.w) continue;
          uint16_t *q = &s.px[yy * s.w + xx];
          if (a == 255) *q = sw(c);
          else {
            uint16_t dv = sw(*q);
            if (keyed && dv == KEY) dv = 0;
            *q = sw(mix565(dv, c, a));
          }
        }
      }
      n -= seg;
      x += seg;
      if (x >= pw) {
        x = 0;
        y++;
      }
    }
  }
}

// ---------------------------------------------------------------- 状態と姿勢

enum class St : uint8_t { Idle, Rec, Asr, Think, Speak, Approve, Error, Sleep, Notify, Happy };

struct Pose {
  const char *frame = nullptr;     // 手の入った 1 枚の絵（f-…）。null なら部品で作る
  const char *head = "head-front";
  char layer[6][17];               // 目・眉・口の部品名（重ねる順）
  int nl = 0;
  float angle = 0;                 // 頭の傾き（度。時計回りが正）
  float bob = 0;                   // 頭（または絵）の上下（px。下が正）
};

struct Anim {
  uint32_t blinkAt = 0, blinkEnd = 0, rng = 2463534242u;
  int mouth = 0;                   // 0 閉じ 1 小 2 大
  uint32_t mouthAt = 0;
  uint32_t rnd() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
  }
  // まばたき中か。3〜6 秒にランダム。閉じている時間は 140ms
  bool blinking(uint32_t now) {
    if (blinkAt == 0) blinkAt = now + 3000 + rnd() % 3000;
    if (now >= blinkAt && now < blinkAt + 140) {
      blinkEnd = blinkAt + 140;
      return true;
    }
    if (now >= blinkAt + 140) blinkAt = now + 3000 + rnd() % 3000;
    return false;
  }
  // 読み上げの口。openness（0..1）が低いと閉じ、中くらいで小、強いと大。ちらつかないよう 80ms は保つ
  int mouthFor(float open, uint32_t now) {
    int want = open < 0.12f ? 0 : open < 0.45f ? 1 : 2;
    if (want != mouth && now - mouthAt >= 80) {
      mouth = want;
      mouthAt = now;
    }
    return mouth;
  }
};

inline void setLayers(Pose &p, std::initializer_list<const char *> names) {
  p.nl = 0;
  for (auto n : names) {
    strncpy(p.layer[p.nl], n, 16);
    p.layer[p.nl][16] = 0;
    p.nl++;
  }
}

inline void turned(Pose &p, char dir, const char *expr) {
  const char *keys[5] = {"e0", "e1", "b0", "b1", "m"};
  p.nl = 0;
  for (auto k : keys) snprintf(p.layer[p.nl++], 17, "%c%s-%s", dir, k, expr);
}

// t: その状態に入ってからの ms。open: 読み上げの口の開き（0..1）
inline Pose pose(St s, uint32_t t, uint32_t now, float open, Anim &an) {
  Pose p;
  const float tw = 6.2831853f, ts = t / 1000.0f, ns = now / 1000.0f;
  bool blink = an.blinking(now);
  switch (s) {
    case St::Idle:
      setLayers(p, {blink ? "eyes-blink" : "eyes-neutral", "brows-neutral", "mouth-smile"});
      p.angle = 1.5f * sinf(tw * ns / 4.0f);
      p.bob = 1.5f * sinf(tw * ns / 3.2f);
      break;
    case St::Rec:   // 耳に手をあてて聞く
      p.frame = "f-listen";
      p.bob = 1.0f * sinf(tw * ns / 1.6f);
      break;
    case St::Asr: {   // 送って聞き取り中: 頭を左右へ向け、うなずく
      bool left = ((t / 1400) & 1) == 0;
      p.head = left ? "head-left" : "head-right";
      turned(p, left ? 'L' : 'R', "listen");
      p.bob = 4.0f * fmaxf(0.0f, sinf(tw * ts / 1.2f));
      break;
    }
    case St::Think:   // 傾けて目を横へ。長いとあごに手
      if ((t % 8000) >= 5000) {
        p.frame = "f-think";
        p.bob = 1.0f * sinf(tw * ns / 2.4f);
      } else {
        setLayers(p, {"eyes-think", "brows-curious", "mouth-think"});
        p.angle = -6.0f + 1.5f * sinf(tw * ns / 2.8f);
        p.bob = 1.0f * sinf(tw * ns / 2.0f);
      }
      break;
    case St::Speak: {
      int m = an.mouthFor(open, now);
      setLayers(p, {blink ? "eyes-blink" : "eyes-neutral", "brows-neutral", m == 0 ? "mouth-neutral" : m == 1 ? "mouth-talk" : "mouth-talk-wide"});
      p.angle = 4.0f * sinf(tw * ns / 2.6f) + 2.0f * open * sinf(tw * ns * 2.3f);
      p.bob = 2.0f * open;
      break;
    }
    case St::Approve:
      setLayers(p, {"eyes-alert", "brows-curious", "mouth-notify"});
      p.angle = (ts < 1.5f ? 3.0f : 1.0f) * sinf(tw * ts * 3.0f);
      p.bob = 1.0f * sinf(tw * ns / 1.4f);
      break;
    case St::Error:
      p.head = "head-right";
      turned(p, 'R', "trbl");
      p.angle = -3.0f + 1.0f * sinf(tw * ns / 3.0f);
      break;
    case St::Sleep:
      setLayers(p, {"eyes-sleep", "brows-neutral", "mouth-sleep"});
      p.angle = 5.0f + 2.0f * sinf(tw * ns / 5.0f);
      p.bob = 2.0f + 1.5f * sinf(tw * ns / 5.0f);
      break;
    case St::Notify:
      p.frame = "f-notify";
      p.bob = 1.5f * sinf(tw * ns / 1.2f);
      break;
    case St::Happy:
      p.frame = "f-happy";
      p.bob = -3.0f * fabsf(sinf(tw * ts * 1.2f / 2.0f));
      break;
  }
  return p;
}

// 話している音の大きさから口の開き（0..1）。pcm の pos 付近の win サンプルの RMS を見る。
// 摩擦音・い/え（ゼロ交差が多い）は口を小さめに
inline float openness(const int16_t *pcm, size_t n, size_t pos, size_t win) {
  if (!pcm || pos >= n) return 0;
  size_t end = pos + win < n ? pos + win : n;
  if (end <= pos + 8) return 0;
  double sum = 0;
  int zc = 0;
  for (size_t i = pos; i < end; i++) {
    sum += (double)pcm[i] * pcm[i];
    if (i > pos && ((pcm[i] >= 0) != (pcm[i - 1] >= 0))) zc++;
  }
  float rms = (float)sqrt(sum / (double)(end - pos));
  float zr = (float)zc / (float)(end - pos);
  float lv = rms / 3500.0f;
  if (lv > 1) lv = 1;
  return zr > 0.25f ? lv * 0.6f : lv;
}

}  // namespace raincore
