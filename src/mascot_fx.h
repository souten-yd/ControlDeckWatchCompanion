// 手続きの相棒（こむぎ以外）の共通の道具。docs/redesign/index.html の G クラス・fx* 関数・q565 の C++ への写し。
// ビットマップは持たない。静的な配列も持たない（M5OS の ELF の読み手が止まるため）。
#pragma once
#include <math.h>
#include <stdint.h>
#include "rain_core.h"

namespace mfx {
constexpr float MTAU = 6.2831853f;
inline float rad(float d) { return d * 0.017453293f; }
inline int I(float v) { return (int)lroundf(v); }
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float mlerp(float a, float b, float f) { return a + (b - a) * f; }

// JS の q565: 0xRRGGBB を RGB565 へ。画面の色は常にこの形
constexpr uint16_t c565(uint32_t rgb) {
  return (uint16_t)((((rgb >> 16) & 255) >> 3) << 11 | (((rgb >> 8) & 255) >> 2) << 5 | ((rgb & 255) >> 3));
}
// JS の mul（暗くする）。0xRRGGBB の各色へ f を掛ける
constexpr uint32_t mulRgb(uint32_t rgb, float f) {
  auto ch = [f](uint32_t v) -> uint32_t { float x = v * f; return x < 0 ? 0 : x > 255 ? 255 : (uint32_t)(x + 0.5f); };
  return ch((rgb >> 16) & 255) << 16 | ch((rgb >> 8) & 255) << 8 | ch(rgb & 255);
}

// 状態の色（3 案で共通の意味。JS の SC・CINK）
constexpr uint16_t SC_REC = c565(0xFF5C74), SC_ASR = c565(0x4CCBE8), SC_THINK = c565(0xB79CFF);
constexpr uint16_t SC_APPROVE = c565(0xFFB52E), SC_NOTIFY = c565(0xFFD23F), CINK = c565(0x101418);
constexpr uint16_t CDROP = c565(0x6EC3FF), CWHITE = 0xFFFF;

// 実機の M5GFX と同じ命令を、JS の G クラスと同じ丸め方（座標・半径は整数へ四捨五入、半径 1 未満は描かない）で呼ぶ口
template<class G>
struct Pen {
  G &g;
  void circle(float x, float y, float r, uint16_t c) { int ri = I(r); if (ri < 1) return; g.fillCircle(I(x), I(y), ri, c); }
  void ellipse(float x, float y, float rx, float ry, uint16_t c) { int a = I(rx), b = I(ry); if (a < 1 || b < 1) return; g.fillEllipse(I(x), I(y), a, b, c); }
  void rrect(float x, float y, float w, float h, float r, uint16_t c) {
    int xi = I(x), yi = I(y), wi = I(w), hi = I(h);
    if (wi < 1 || hi < 1) return;
    int ri = I(r);
    if (ri > (wi >> 1)) ri = wi >> 1;
    if (ri > (hi >> 1)) ri = hi >> 1;
    if (ri < 0) ri = 0;
    g.fillRoundRect(xi, yi, wi, hi, ri, c);
  }
  void tri(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) { g.fillTriangle(I(x0), I(y0), I(x1), I(y1), I(x2), I(y2), c); }
  void wide(float x0, float y0, float x1, float y1, float r, uint16_t c) { g.drawWideLine(I(x0), I(y0), I(x1), I(y1), r < 0.5f ? 0.5f : r, c); }
  // M5GFX の fillArc: 度・0 度が 3 時・時計回り。r0〜r1 の帯
  void arc(float x, float y, float r0, float r1, float a0, float a1, uint16_t c) {
    float lo = r0 < r1 ? r0 : r1, hi = r0 < r1 ? r1 : r0;
    if (a1 <= a0 || hi < 1) return;
    g.fillArc(I(x), I(y), I(lo), I(hi), a0, a1, c);
  }
};

template<class P> void fxStar(P &g, float x, float y, float r, uint16_t c) {
  g.tri(x, y - r, x - r * .28f, y, x + r * .28f, y, c);
  g.tri(x, y + r, x - r * .28f, y, x + r * .28f, y, c);
  g.tri(x - r, y, x, y - r * .28f, x, y + r * .28f, c);
  g.tri(x + r, y, x, y - r * .28f, x, y + r * .28f, c);
}
template<class P> void fxDrop(P &g, float x, float y, float r, uint16_t c) {
  g.tri(x, y - r * 2.1f, x - r * .9f, y - r * .3f, x + r * .9f, y - r * .3f, c);
  g.circle(x, y, r, c);
}
template<class P> void fxBang(P &g, float x, float y, float r, uint16_t bg, uint16_t fg) {
  g.circle(x, y, r, bg);
  g.rrect(x - r * .16f, y - r * .62f, r * .34f, r * .74f, r * .16f, fg);
  g.circle(x, y + r * .48f, r * .17f, fg);
}
template<class P> void fxBell(P &g, float x, float y, float r, uint16_t bg, uint16_t fg, uint32_t now) {
  g.circle(x, y, r, bg);
  g.circle(x, y, r * .36f, fg);
  if ((now / 260) % 2) { g.arc(x, y, r + 3, r + 6, -40, 40, bg); g.arc(x, y, r + 3, r + 6, 140, 220, bg); }
}
template<class P> void fxZ(P &g, float x, float y, float s, float t, uint16_t c) {
  for (int k = 0; k < 3; k++) {
    float p = fmodf(t / 1700.0f + k / 3.0f, 1.0f);
    if (p > .9f) continue;
    float r = (4 + p * 9) * s;
    g.arc(x + p * 38 * s, y - p * 62 * s, fmaxf(1, r - 2 * s - 1), r, 0, 360, c);
  }
}
// 声・録音のレベルの音の波。JS は半径の大きい fillArc（-22..22 度と 158..202 度）。実機では 1 つの fillArc が半径ぶんの行を舐めて重いので、
// 同じ弧を太線 3 本（丸い端）でなぞる（見た目の差は 2px 未満）
template<class P> void fxSound(P &g, float x, float y, float r, float s, float lv, uint16_t c) {
  int n = 1 + (int)(lv * 2.99f);
  for (int k = 0; k < n; k++) {
    float a = r + k * 13 * s + 2.5f * s;   // 帯の中心の半径
    for (int side = 0; side < 2; side++) {
      float base = side ? 158.0f : -22.0f;
      float px = x + a * cosf(rad(base)), py = y + a * sinf(rad(base));
      for (int i = 1; i <= 3; i++) {
        float ang = base + 44.0f * i / 3.0f;
        float qx = x + a * cosf(rad(ang)), qy = y + a * sinf(rad(ang));
        g.wide(px, py, qx, qy, 2.5f * s, c);
        px = qx; py = qy;
      }
    }
  }
}
template<class P> void fxThink(P &g, float x, float y, float s, uint32_t now, uint16_t c) {
  int on = (now / 320) % 3;
  for (int k = 0; k < 3; k++) g.circle(x + k * 20 * s, y - k * 22 * s, (5 + k * 3.5f + (k == on ? 2.5f : 0)) * s, c);
}
}  // namespace mfx
