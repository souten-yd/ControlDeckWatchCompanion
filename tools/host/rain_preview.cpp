// 相棒の核（src/rain_core.h）を PC でビルドし、状態ごとの絵を PPM に書く。実機と同じ RLE の描き込み・姿勢の選び方を使い、
// 頭の回転だけは M5GFX の pushRotateZoom（最近傍）の代わりに同じ向きの最近傍を自前で書いている。
// 使い方: rain_preview <rain.pack> <状態> <状態に入って何 ms> <口の開き 0..1> <まばたき 0/1> <出力.ppm> [目の向き -1/1]
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include "../../src/rain_core.h"
using namespace raincore;

int main(int argc, char **argv) {
  if (argc < 7) return 2;
  FILE *f = fopen(argv[1], "rb");
  if (!f) return 3;
  std::vector<uint8_t> buf;
  uint8_t tmp[65536];
  size_t n;
  while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) buf.insert(buf.end(), tmp, tmp + n);
  fclose(f);
  static Pack pk;
  if (!parse(pk, buf.data(), buf.size())) return 4;
  std::string name = argv[2];
  const char *names[] = {"idle", "rec", "asr", "think", "speak", "approve", "error", "sleep", "notify", "happy"};
  int si = -1;
  for (int i = 0; i < 10; i++)
    if (name == names[i]) si = i;
  if (si < 0) return 5;
  uint32_t t = atoi(argv[3]), now = 100000 + t;
  float open = atof(argv[4]);
  Anim an;
  an.blinkAt = atoi(argv[5]) ? now - 10 : now + 100000;
  an.mouthAt = 0;
  if (argc > 7 && atoi(argv[7])) {   // kizuna: 目を左右へ動かしている最中の絵（-1 左・1 右）
    an.gazeAt = now - 10;
    an.gazeEnd = now + 500;
    an.gazeDir = atoi(argv[7]);
  }
  Pose p = pk.kz ? pose_kz((St)si, t, now, open, an) : pose((St)si, t, now, open, an);
  const int W = 466, H = 466, TOP = 40;
  std::vector<uint16_t> cv(W * H, 0);
  Surf d{cv.data(), W, H};
  int bx = (W - pk.ow) / 2, by = TOP, bob = (int)lroundf(p.bob);
  if (p.frame) {
    const Part *fr = find(pk, p.frame);
    blit(d, *fr, bx + fr->x, by + fr->y + bob);
  } else {
    blit(d, *find(pk, "body"), bx + find(pk, "body")->x, by + find(pk, "body")->y + (pk.kz ? bob : 0));
    std::vector<uint16_t> head(pk.headW * pk.headH, sw(KEY));
    Surf hs{head.data(), pk.headW, pk.headH};
    const Part *h = find(pk, p.head);
    blit(hs, *h, h->x - pk.headX, h->y - pk.headY, true);
    for (int i = 0; i < p.nl; i++) {
      const Part *q = find(pk, p.layer[i]);
      if (!q) {
        fprintf(stderr, "missing %s\n", p.layer[i]);
        return 6;
      }
      blit(hs, *q, q->x - pk.headX, q->y - pk.headY, true);
    }
    if (pk.kz) {   // kizuna: 体ごと上下・頭は首の線を軸にずらして傾ける（src/rain.cpp と同じ shear_blit）
      Surf dd{cv.data(), W, H};
      Surf hh{head.data(), pk.headW, pk.headH};
      shear_blit(dd, hh, bx + pk.headX, by + pk.headY + bob, p.lean);
    } else {
    float a = p.angle * 3.14159265f / 180.0f, c = cosf(a), s = sinf(a);
    float px = pk.neckX - pk.headX, py = pk.neckY - pk.headY, dx = bx + pk.neckX, dy = by + pk.neckY + bob;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float rx = x - dx, ry = y - dy;
        int sx = (int)floorf(px + rx * c + ry * s + 0.5f), sy = (int)floorf(py - rx * s + ry * c + 0.5f);   // 逆回転（時計回りが正）
        if (sx < 0 || sy < 0 || sx >= pk.headW || sy >= pk.headH) continue;
        uint16_t v = sw(head[sy * pk.headW + sx]);
        if (v != KEY) cv[y * W + x] = sw(v);
      }
    }
  }
  FILE *o = fopen(argv[6], "wb");
  fprintf(o, "P6\n%d %d\n255\n", W, H);
  for (int i = 0; i < W * H; i++) {
    uint16_t v = sw(cv[i]);
    uint8_t rgb[3] = {(uint8_t)(((v >> 11) & 31) * 255 / 31), (uint8_t)(((v >> 5) & 63) * 255 / 63), (uint8_t)((v & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, o);
  }
  fclose(o);
  return 0;
}
