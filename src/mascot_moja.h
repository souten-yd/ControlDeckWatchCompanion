// もじゃまる（相棒 cfg.rain=4）: ミント色の毛玉。長い耳が状態のアンテナ。docs/redesign/index.html の drawMoja（A 案）の C++ への写し。
// 単位は体の半径 80。466 の画面で scale 1（こむぎと同じく side/466）。命令は円・楕円・角丸・三角・太線・弧だけ。ビットマップなし。
#pragma once
#include "mascot_fx.h"

namespace mascot_moja {
template<class G>
void drawAt(G &gr, int side, float cx, float cy, raincore::St state, uint32_t now, float voice, bool blink) {
  using raincore::St;
  using namespace mfx;
  if (side < 64) return;
  const float scale = side / 466.0f;
  const float t = static_cast<float>(now % 360000U);
  voice = clampf(voice, 0, 1);
  constexpr uint16_t FUR = c565(0x6FD9A8), FURD = c565(0x3A9C78), BELLY = c565(0xC6F6DC), FOOT = c565(0xFFA24A);
  constexpr uint16_t EARIN = c565(0xFFD98A), EINK = c565(0x10302A), TONGUE = c565(0xFF7E8E), ZC = c565(0x5A8F7C);
  constexpr uint16_t SICK = c565(0x9FC2C0), SICKD = c565(0x6A8C8C), SHADOW = c565(0x0B1411);
  Pen<G> g{gr};
  auto S = [scale](float v) { return v * scale; };
  const float beat = sinf(t / 210), drift = sinf(t / 410), slow = sinf(t / 900);
  float dx = 0, dy = 0, sx = 1, sy = 1, eL = 54, eR = 54, gx = 0, gy = 0, eyeR = 19, pupR = 9, jit = 1.2f;
  uint16_t fur = FUR, furD = FURD;
  switch (state) {
    case St::Idle: {
      sy = 1 + .025f * slow; sx = 1 - .015f * slow; dy = 2 * drift;
      const uint32_t p = now % 6400;
      if (p > 4000 && p < 4900) gx = -6; else if (p > 5000 && p < 5900) gx = 6;
      if (p < 360) eL = 54 - 28 * sinf(p / 360.0f * 3.1415927f);
      break;
    }
    case St::Rec: eL = eR = 6 + 3 * beat; sy = 1.05f; sx = .97f; dy = -4; eyeR = 21; pupR = 10; break;
    case St::Asr: dy = 6 * fabsf(sinf(t / 170)); gx = 6 * (sinf(t / 520) > 0 ? 1.f : sinf(t / 520) < 0 ? -1.f : 0.f);
      eL = 26 + 22 * sinf(t / 170); eR = 26 - 22 * sinf(t / 170); break;
    case St::Think: dx = 5 * drift; gx = -6; gy = -7; eL = 82 + 5 * drift; eR = 14 + 4 * beat; break;
    case St::Speak: dy = -5 * voice; sy = 1 + .04f * voice; sx = 1 - .02f * voice; eL = eR = 46 - 18 * voice; break;
    case St::Approve: eL = eR = 2; dx = 1.6f * sinf(t / 42); eyeR = 22; pupR = 6; break;
    case St::Error: dx = 4 * sinf(t / 36); eL = eR = 128; fur = SICK; furD = SICKD; jit = 3.5f; break;
    case St::Sleep: sy = .84f + .03f * slow; sx = 1.09f - .02f * slow; dy = 12; eL = eR = 118; break;
    case St::Notify: { const float hh = fmaxf(0, sinf(t / 260)); dy = -16 * hh; sy = 1 + .05f * hh; eL = 18; eR = 18 + 30 * fmaxf(0, beat); break; }
    case St::Happy: { const float b = fabsf(sinf(t / 190)); dy = -28 * b; sy = .9f + .16f * b; sx = 1.07f - .1f * b; eL = eR = 34 + 40 * sinf(t / 95); break; }
  }
  const float bx = cx + S(dx), by = cy + S(dy);
  auto X = [&](float v) { return bx + S(v); };
  auto Y = [&](float v) { return by + S(v); };
  auto R = [&](float v) { return fmaxf(1, S(v)); };
  { const float k = clampf(1 + dy / 70, .5f, 1.05f); g.ellipse(cx, cy + S(104), R(78 * k), R(9 * k), SHADOW); }
  if (state != St::Sleep) { g.ellipse(X(-34), Y(93 * sy), R(24), R(12), FOOT); g.ellipse(X(34), Y(93 * sy), R(24), R(12), FOOT); }
  // 耳: 太線 1 本＋先の毛玉。角度（度）は真上から外へ
  for (int e = -1; e <= 1; e += 2) {
    const float ang = e < 0 ? eL : eR;
    const float ax = e * 44, ay = -54 * sy, L = 58;
    const float tx = ax + e * L * sinf(rad(ang)), ty = ay - L * cosf(rad(ang));
    g.wide(X(ax), Y(ay), X(tx), Y(ty), R(15), furD);
    g.wide(X(ax), Y(ay), X(tx), Y(ty), R(7), EARIN);
    g.circle(X(tx), Y(ty), R(16), furD);
    g.circle(X(tx) - R(1), Y(ty) - R(2), R(13), fur);
  }
  // 毛: 輪郭に小さな円を 16 個。暗い色で 1 周、明るい色で少し内側にもう 1 周（二階調の陰）
  for (int pass = 0; pass < 2; pass++) {
    const float rr = pass ? 75 : 80, cr = pass ? 13 : 16, ox = pass ? -2 : 0, oy = pass ? -4 : 0;
    const uint16_t col = pass ? fur : furD;
    for (int i = 0; i < 16; i++) {
      const float a = i * MTAU / 16, wv = sinf(t / 300 + i * 1.7f) * jit;
      g.circle(X(ox + (rr + wv) * sx * cosf(a)), Y(oy + (rr + wv) * sy * sinf(a)), R(cr + (i % 2 ? 3 : 0)), col);
    }
    g.ellipse(X(ox), Y(oy), R(rr * sx), R(rr * sy), col);
  }
  g.ellipse(X(0), Y(46 * sy), R(38), R(22 * sy), BELLY);
  // 目: 寄り目の白目 2 つ
  const float ey = -16 * sy;
  for (int s = -1; s <= 1; s += 2) {
    const float ex = s * 20;
    if (state == St::Happy) { g.arc(X(ex), Y(ey + 6), R(9), R(14), 200, 340, EINK); continue; }
    if (state == St::Sleep) { g.arc(X(ex), Y(ey - 4), R(9), R(13), 20, 160, EINK); continue; }
    g.circle(X(ex), Y(ey), R(eyeR + 3), furD);
    g.circle(X(ex), Y(ey), R(eyeR), CWHITE);
    if (state == St::Error) {
      g.wide(X(ex - 9), Y(ey - 9), X(ex + 9), Y(ey + 9), R(3), EINK);
      g.wide(X(ex + 9), Y(ey - 9), X(ex - 9), Y(ey + 9), R(3), EINK);
      continue;
    }
    if (blink) { g.circle(X(ex), Y(ey), R(eyeR), fur); g.wide(X(ex - 12), Y(ey), X(ex + 12), Y(ey), R(3), EINK); continue; }
    g.circle(X(ex + gx - s * 3), Y(ey + gy), R(pupR), EINK);
    g.circle(X(ex + gx - s * 3 - 3), Y(ey + gy - 4), R(3), CWHITE);
  }
  // 口: 出っ歯が 1 本
  const float my = 22 * sy;
  if (state == St::Speak) {
    const float op = 4 + 17 * voice;
    g.ellipse(X(0), Y(my + 4), R(15), R(op), EINK);
    if (op > 11) g.ellipse(X(0), Y(my + 4 + op * .45f), R(9), R(op * .4f), TONGUE);
    g.rrect(X(-5), Y(my + 4 - op), R(10), R(8), R(2), CWHITE);
  } else if (state == St::Happy) {
    g.arc(X(0), Y(my - 2), 0, R(20), 0, 180, EINK);
    g.ellipse(X(0), Y(my + 11), R(10), R(6), TONGUE);
    g.rrect(X(-5), Y(my - 2), R(10), R(8), R(2), CWHITE);
  } else if (state == St::Rec || state == St::Approve) {
    g.circle(X(0), Y(my + 5), R(6), EINK);
  } else if (state == St::Think) {
    g.wide(X(-4), Y(my + 5), X(12), Y(my + 2), R(3), EINK);
  } else if (state == St::Error) {
    for (int k = 0; k < 4; k++) g.wide(X(-15 + k * 8), Y(my + (k % 2 ? 2 : 9)), X(-7 + k * 8), Y(my + (k % 2 ? 9 : 2)), R(2.5f), EINK);
  } else if (state == St::Sleep) {
    g.circle(X(0), Y(my + 2), R(4), EINK);
  } else {
    g.arc(X(0), Y(my - 5), R(11), R(16), 20, 160, EINK);
    g.rrect(X(-5), Y(my + 7), R(10), R(9), R(2), CWHITE);
  }
  // 状態ごとの小物
  switch (state) {
    case St::Rec: fxSound(g, bx, by, S(104), scale, voice, SC_REC); break;
    case St::Asr: { const int on = (now / 200) % 3; for (int k = 0; k < 3; k++) g.circle(X(-24 + k * 24), Y(118), R(k == on ? 8 : 5), SC_ASR); break; }
    case St::Think: fxThink(g, X(70), Y(-74), scale, now, SC_THINK); break;
    case St::Approve: fxBang(g, X(92), Y(-80), R(22 + 2 * beat), SC_APPROVE, CINK); break;
    case St::Error: fxDrop(g, X(-92), Y(-40 + fmodf(t / 9, 30)), R(8), CDROP); break;
    case St::Sleep: fxZ(g, X(58), Y(-58), scale, t, ZC); break;
    case St::Notify: fxBell(g, X(92), Y(-76), R(17), SC_NOTIFY, CINK, now); break;
    case St::Happy: {
      const float k = .6f + .4f * fabsf(beat);
      fxStar(g, X(-104), Y(-70), R(16 * k), SC_NOTIFY);
      fxStar(g, X(108), Y(-46), R(20 * (1.6f - k)), SC_NOTIFY);
      fxStar(g, X(96), Y(-104), R(9), CWHITE);
      break;
    }
    default: break;
  }
}
template<class G>
void draw(G &g, int w, int h, raincore::St state, uint32_t now, float voice, bool blink) {
  const int side = w < h ? w : h;
  drawAt(g, side, w * 0.5f, h * 0.5f - 14 * (side / 466.0f), state, now, voice, blink);
}
}  // namespace mascot_moja
