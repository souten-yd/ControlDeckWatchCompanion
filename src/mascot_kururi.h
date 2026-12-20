// くるり（相棒 cfg.rain=5）: ふじ色の子ねこ。しっぽの弧と三角の耳。docs/redesign/index.html の drawKururi（C 案）の C++ への写し。
// 単位は頭の楕円 80×68。466 の画面で scale 1（こむぎと同じく side/466）。ビットマップなし。
// 見本との差: 縁を回る大きなしっぽの輪（待ち受けの電池表示）は画面の再設計の段なのでここには無い。ここはキャラクター本体だけ。
#pragma once
#include "mascot_fx.h"

namespace mascot_kururi {
template<class G>
void drawAt(G &gr, int side, float cx, float cy, raincore::St state, uint32_t now, float voice, bool blink) {
  using raincore::St;
  using namespace mfx;
  if (side < 64) return;
  const float scale = side / 466.0f;
  const float t = static_cast<float>(now % 360000U);
  voice = clampf(voice, 0, 1);
  constexpr uint16_t FUR = c565(0xB6A0FF), FURD = c565(0x7A60D8), MUZ = c565(0xF0E9FF), INNER = c565(0xFF8FA6);
  constexpr uint16_t KINK = c565(0x221A44), TIP = c565(0xFFF2D0), TONGUE = c565(0xFF8FA6), ZC = c565(0x7A6FB0);
  constexpr uint16_t SICK = c565(0xB9B4D6), SICKD = c565(0x8580AE), SHADOW = c565(0x0E0B19);
  Pen<G> g{gr};
  auto S = [scale](float v) { return v * scale; };
  const float beat = sinf(t / 210), drift = sinf(t / 410), slow = sinf(t / 900);
  float dx = 0, dy = 0, eLx = -60, eLy = -112, eRx = 60, eRy = -112, wag = 12 * drift;
  float eyeRx = 10, eyeRy = 14, gx = 0, gy = 0;
  uint16_t fur = FUR, furD = FURD;
  bool puffed = false, spin = false;
  int paws = 0;
  switch (state) {
    case St::Idle: {
      dy = 2 * slow;
      const uint32_t p = now % 5800;
      if (p < 300) { const float k = sinf(p / 300.0f * 3.1415927f); eRx = 60 + 10 * k; eRy = -112 + 14 * k; }
      if (p > 3600 && p < 4500) gx = -4; else if (p > 4600 && p < 5400) gx = 4;
      break;
    }
    case St::Rec: eLx = -46; eLy = -128 + 2 * beat; eRx = 46; eRy = -128 - 2 * beat; eyeRx = 12; eyeRy = 17; dy = -3; wag = 0; break;
    case St::Asr: {
      const float s = sinf(t / 170);
      eLx = -58 - 8 * s; eLy = -116 + 8 * s; eRx = 58 - 8 * s; eRy = -116 - 8 * s;
      gx = 4 * (sinf(t / 520) > 0 ? 1.f : sinf(t / 520) < 0 ? -1.f : 0.f); dy = 4 * fabsf(s);
      break;
    }
    case St::Think: dx = 4 * drift; eLx = -70; eLy = -104; eRx = 64; eRy = -116; gx = 3; gy = -5; spin = true; paws = 1; break;
    case St::Speak: dy = -4 * voice; wag = 18 * sinf(t / 160); break;
    case St::Approve: eLx = -50; eLy = -122; eRx = 50; eRy = -122; dx = 1.5f * sinf(t / 42); eyeRx = 15; eyeRy = 17; wag = 0; paws = 2; break;
    case St::Error: dx = 4 * sinf(t / 36); eLx = -112; eLy = -58; eRx = 112; eRy = -58; fur = SICK; furD = SICKD; puffed = true; wag = 0; break;
    case St::Sleep: dy = 14 + 2 * slow; eLx = -82; eLy = -86; eRx = 82; eRy = -86; wag = 0; break;
    case St::Notify: { const float hh = fmaxf(0, sinf(t / 260)); dy = -12 * hh; eLx = -54; eLy = -120; eRx = 54 + 8 * beat; eRy = -122; wag = 24 * beat; break; }
    case St::Happy: { const float b = fabsf(sinf(t / 190)); dy = -24 * b; eLx = -58; eLy = -116 - 6 * b; eRx = 58; eRy = -116 - 6 * b; wag = 30 * sinf(t / 80); break; }
  }
  const float bx = cx + S(dx), by = cy + S(dy);
  auto X = [&](float v) { return bx + S(v); };
  auto Y = [&](float v) { return by + S(v); };
  auto R = [&](float v) { return fmaxf(1, S(v)); };
  { const float k = clampf(1 + dy / 70, .5f, 1.05f); g.ellipse(cx, cy + S(98), R(76 * k), R(9 * k), SHADOW); }
  // しっぽ: 弧 1 本＋先の丸。考え中はくるくる回る
  {
    const float tx = X(56), ty = cy + S(62);
    if (spin) {
      const float a = fmodf(t / 4, 360);
      g.arc(tx, ty, R(26), R(42), a, a + 250, furD);
      g.circle(tx + cosf(rad(a)) * S(34), ty + sinf(rad(a)) * S(34), R(12), TIP);
    } else {
      const float a0 = -110 + wag, a1 = 100;
      g.arc(tx, ty, R(26), R(42), a0, a1, furD);
      g.circle(tx + cosf(rad(a0)) * S(34), ty + sinf(rad(a0)) * S(34), R(12), TIP);
    }
  }
  // 体と前足
  g.ellipse(X(0), cy + S(64), R(48), R(30), furD);
  g.ellipse(X(-2), cy + S(62), R(44), R(27), fur);
  g.ellipse(X(0), cy + S(70), R(24), R(18), MUZ);
  // 耳: 三角。先の位置を状態で動かす（立つ・寝る・横に倒れる）
  for (int s = -1; s <= 1; s += 2) {
    const float tpx = s < 0 ? eLx : eRx, tpy = s < 0 ? eLy : eRy;
    const float ax = s * 68, ay = -28, bx2 = s * 16, by2 = -60;
    g.tri(X(ax), Y(ay), X(bx2), Y(by2), X(tpx), Y(tpy), furD);
    const float mx = (ax + bx2 + tpx) / 3, my = (ay + by2 + tpy) / 3;
    auto q = [](float m, float p) { return mlerp(m, p, .58f); };
    g.tri(X(q(mx, ax)), Y(q(my, ay) + 6), X(q(mx, bx2)), Y(q(my, by2) + 6), X(q(mx, tpx)), Y(q(my, tpy) + 6), INNER);
  }
  // 毛の逆立ち（エラーのときだけ）
  if (puffed) {
    for (int i = 0; i < 14; i++) {
      const float a = i * MTAU / 14 + .2f, j = 1 + .12f * sinf(t / 50 + i * 2);
      g.tri(X(cosf(a - .16f) * 76), Y(sinf(a - .16f) * 64), X(cosf(a + .16f) * 76), Y(sinf(a + .16f) * 64), X(cosf(a) * 104 * j), Y(sinf(a) * 90 * j), furD);
    }
  }
  // ほおの毛
  for (int s = -1; s <= 1; s += 2) g.tri(X(s * 70), Y(4), X(s * 100), Y(20), X(s * 66), Y(36), furD);
  g.ellipse(X(0), Y(0), R(80), R(68), furD);
  g.ellipse(X(-2), Y(-3), R(76), R(64), fur);
  g.ellipse(X(0), Y(24), R(36), R(25), MUZ);
  // ひげ
  for (int s = -1; s <= 1; s += 2) {
    g.wide(X(s * 44), Y(22), X(s * 74), Y(16), R(1.3f), MUZ);
    g.wide(X(s * 44), Y(30), X(s * 72), Y(34), R(1.3f), MUZ);
  }
  // 目
  const float ey = -10;
  for (int s = -1; s <= 1; s += 2) {
    const float ex = s * 33;
    if (state == St::Happy) g.arc(X(ex), Y(ey + 6), R(8), R(13), 200, 340, KINK);
    else if (state == St::Sleep) g.arc(X(ex), Y(ey - 4), R(8), R(12), 20, 160, KINK);
    else if (state == St::Error) {
      g.wide(X(ex - s * 10), Y(ey - 8), X(ex + s * 6), Y(ey), R(3), KINK);
      g.wide(X(ex - s * 10), Y(ey + 8), X(ex + s * 6), Y(ey), R(3), KINK);
    } else if (blink || (state == St::Think && s == -1)) {
      g.wide(X(ex - 10), Y(ey + 2), X(ex + 10), Y(ey + 2), R(3), KINK);
    } else {
      g.ellipse(X(ex + gx), Y(ey + gy), R(eyeRx), R(eyeRy), KINK);
      g.circle(X(ex + gx - 3), Y(ey + gy - 6), R(state == St::Approve ? 5 : 4), CWHITE);
      if (state == St::Approve) g.circle(X(ex + gx + 5), Y(ey + gy + 6), R(3), CWHITE);
    }
  }
  // 鼻と口
  g.tri(X(-6), Y(10), X(6), Y(10), X(0), Y(17), INNER);
  if (state == St::Speak) {
    const float op = 2 + 13 * voice;
    g.ellipse(X(0), Y(24 + op * .5f), R(9), R(op), KINK);
    if (op > 9) g.ellipse(X(0), Y(24 + op * .95f), R(5), R(op * .38f), TONGUE);
  } else if (state == St::Happy) {
    g.arc(X(0), Y(20), 0, R(13), 0, 180, KINK);
    g.ellipse(X(0), Y(28), R(6), R(4), TONGUE);
  } else if (state == St::Rec) {
    g.circle(X(0), Y(26), R(4.5f), KINK);
  } else if (state == St::Error) {
    for (int k = 0; k < 4; k++) g.wide(X(-12 + k * 6), Y(k % 2 ? 22 : 28), X(-6 + k * 6), Y(k % 2 ? 28 : 22), R(2), KINK);
  } else {
    g.arc(X(-7), Y(17), R(4.5f), R(7.5f), 10, 170, KINK);
    g.arc(X(7), Y(17), R(4.5f), R(7.5f), 10, 170, KINK);
  }
  // 前足
  if (paws == 1) {
    g.circle(X(-18), cy + S(88), R(11), MUZ);
    g.circle(X(22), Y(46), R(12), furD);
    g.circle(X(21), Y(45), R(10), MUZ);
  } else if (paws == 2) {
    g.circle(X(-56), Y(56), R(13), furD); g.circle(X(-56), Y(55), R(11), MUZ);
    g.circle(X(56), Y(56), R(13), furD); g.circle(X(56), Y(55), R(11), MUZ);
  } else if (state != St::Sleep) {
    g.circle(X(-18), cy + S(88), R(11), MUZ);
    g.circle(X(18), cy + S(88), R(11), MUZ);
  }
  // 状態ごとの小物
  switch (state) {
    case St::Rec: fxSound(g, bx, by, S(108), scale, voice, SC_REC); break;
    case St::Asr: { const int on = (now / 200) % 3; for (int k = 0; k < 3; k++) g.circle(cx + S(-24 + k * 24), cy + S(124), R(k == on ? 8 : 5), SC_ASR); break; }
    case St::Think: fxThink(g, X(-84), Y(-84), scale, now, SC_THINK); break;
    case St::Approve: fxBang(g, X(96), Y(-84), R(22 + 2 * beat), SC_APPROVE, CINK); break;
    case St::Error: fxDrop(g, X(-112), Y(-56 + fmodf(t / 9, 30)), R(8), CDROP); break;
    case St::Sleep: fxZ(g, X(70), Y(-52), scale, t, ZC); break;
    case St::Notify: fxBell(g, X(98), Y(-82), R(17), SC_NOTIFY, CINK, now); break;
    case St::Happy: {
      const float k = .6f + .4f * fabsf(beat);
      fxStar(g, X(-112), Y(-64), R(16 * k), SC_NOTIFY);
      fxStar(g, X(114), Y(-34), R(20 * (1.6f - k)), SC_NOTIFY);
      fxStar(g, X(104), Y(-96), R(9), CWHITE);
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
}  // namespace mascot_kururi
