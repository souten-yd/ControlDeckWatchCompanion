// Komugi: original compact, colour-independent visual states. No bitmap or extra framebuffer.
#pragma once
#include <initializer_list>
#include "rain_core.h"
#include "mascot_kururi.h"
#include "mascot_moja.h"

namespace mascot {
template<class G>
void drawAt(G &g, int side, int centerX, int centerY, raincore::St state, uint32_t now, float voice, bool blink, bool anchorX = false) {
  using raincore::St;
  if (side < 64) return;
  auto s = [side](int n) { return n * side / 466; };
  const float t = static_cast<float>(now % 360000U);
  const float beat = sinf(t / 210.0f), drift = sinf(t / 410.0f);
  const int sway = state == St::Think ? int(12 * drift) : state == St::Error ? int(9 * beat) : 0;
  const int bob = state == St::Happy ? -int(16 * fabsf(beat)) :
                  state == St::Sleep ? int(3 * drift) : state == St::Speak ? -int(6 * fabsf(beat)) :
                  int(4 * drift);
  const int wiggle = state == St::Rec ? int(7 * beat) : state == St::Notify ? int(6 * drift) : 0;
  const int x = centerX + (anchorX ? 0 : s(sway)), y = centerY + s(bob);
  constexpr uint16_t ink = 0x18E8, rim = 0x35CE, cream = 0xFF58, white = 0xFFDB;
  constexpr uint16_t peach = 0xFBCD, lilac = 0xAEBF, aqua = 0x561D, gold = 0xFE07;
  constexpr uint16_t rose = 0xFB70, twilight = 0x212D;
  uint16_t accent = state == St::Error ? rose : state == St::Approve ? gold :
                    (state == St::Think || state == St::Asr) ? lilac :
                    state == St::Sleep ? rim : aqua;
  auto oval = [&](int dx,int dy,int a,int b,uint16_t c){g.fillEllipse(x+s(dx),y+s(dy),s(a),s(b),c);};
  auto dot = [&](int dx,int dy,int r,uint16_t c){g.fillCircle(x+s(dx),y+s(dy),s(r),c);};
  auto bar = [&](int dx,int dy,int a,int b,int r,uint16_t c){g.fillRoundRect(x+s(dx),y+s(dy),s(a),s(b),s(r),c);};
  oval(0,106,105,13,twilight);
  oval(-63,79,29,27,rim); oval(63,79,29,27,rim);
  oval(-52,-79-wiggle,24,38,rim); oval(52,-79+wiggle,24,38,rim);
  oval(-52,-85-wiggle,15,23,accent); oval(52,-85+wiggle,15,23,accent);
  oval(0,0,123,96,rim); oval(0,-5,115,89,cream);
  oval(0,-48,72,25,white);
  bar(-31,59,62,18,8,accent);
  oval(-68,14,17,9,peach); oval(68,14,17,9,peach);
  if (state == St::Rec) { dot(-150,0,9,rose); dot(150,0,9,rose); }
  if (state == St::Happy) { dot(-139,-58,6,gold); dot(141,-38,9,gold); dot(150,-72,4,white); }
  if (state == St::Asr || state == St::Think) {
    for(int n=0;n<3;++n) dot(-31+n*31,122,n==int(now/250%3)?9:5,lilac);
  }
  if (state == St::Approve) { bar(142,-50,10,30,4,gold); dot(147,-11,6,gold); }
  if (state == St::Notify) { dot(143,-36,12,aqua); dot(143,-36,5,white); }
  if (state == St::Error) {
    for(int a : {-40,40}) {
      g.drawLine(x+s(a-9),y-s(15),x+s(a+9),y+s(3),ink);
      g.drawLine(x+s(a+9),y-s(15),x+s(a-9),y+s(3),ink);
    }
    oval(0,28,10,6,ink);
    return;
  }
  if (state == St::Sleep || state == St::Happy || blink) {
    for(int a : {-40,40}) {
      bar(a-13,-8,26,7,3,ink);
      if(state==St::Happy){dot(a,-10,7,ink);}
    }
  } else {
    oval(-40,-10,12,state==St::Rec?20:16,ink); oval(40,-10,12,state==St::Rec?20:16,ink);
    dot(-43,-15,4,white); dot(37,-15,4,white);
  }
  if (state == St::Speak) {
    int open=voice<0?0:voice>1?18:int(voice*18);
    oval(0,25,12,6+open,ink);
    if(open>7) oval(0,32,7,4,peach);
  } else if (state == St::Rec || state == St::Approve) {
    oval(0,24,9,9,ink);
  } else if(state == St::Sleep) {
    oval(0,26,7,5,ink);
  } else {
    oval(0,24,state==St::Happy?20:13,10,ink);
    oval(0,17,state==St::Happy?21:14,9,cream);
  }
}
template<class G>
void draw(G &g, int w, int h, raincore::St state, uint32_t now, float voice, bool blink) {
  const int side = w < h ? w : h;
  drawAt(g, side, w / 2, h / 2 - 46 * side / 466, state, now, voice, blink);
}

// 手続きで描く相棒の振り分け（cfg.rain: 3 こむぎ・4 もじゃまる・5 くるり）。ほかの値はこむぎ
template<class G>
void drawKind(G &g, int kind, int w, int h, raincore::St state, uint32_t now, float voice, bool blink) {
  if (kind == 4) mascot_moja::draw(g, w, h, state, now, voice, blink);
  else if (kind == 5) mascot_kururi::draw(g, w, h, state, now, voice, blink);
  else draw(g, w, h, state, now, voice, blink);
}

} // namespace mascot
