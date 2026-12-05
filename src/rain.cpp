#include "rain.h"

extern const uint8_t rain_pack_start[] asm("_binary_assets_companions_rain_rain_pack_start");
extern const uint8_t rain_pack_end[] asm("_binary_assets_companions_rain_rain_pack_end");

namespace rain {
namespace {
raincore::Pack pk;
raincore::Anim an;
bool ok = false;
M5Canvas base(&M5.Display), work(&M5.Display);   // 頭だけ（抜き色の地）。base は頭 1 枚、work は base に目・眉・口を重ねたもの
char baseHead[17] = "";
St curState = St::Idle;
uint32_t stateAt = 0;
constexpr int TOP = 40;   // O の上端の画面 y

raincore::Surf surfOf(M5Canvas &c) { return {(uint16_t *)c.getBuffer(), (int)c.width(), (int)c.height()}; }
}  // namespace

int originX() { return (466 - pk.ow) / 2; }
int originY() { return TOP; }

bool begin() {
  if (ok) return true;
  if (!raincore::parse(pk, rain_pack_start, (size_t)(rain_pack_end - rain_pack_start))) return false;
  for (auto *c : {&base, &work}) {
    c->setColorDepth(16);
    c->setPsram(true);
    if (!c->createSprite(pk.headW, pk.headH)) return false;
  }
  work.setPivot(pk.neckX - pk.headX, pk.neckY - pk.headY);
  ok = true;
  return true;
}

bool ready() { return ok; }

bool eyesClosed(uint32_t now) { return an.blinking(now); }

float openness(const int16_t *pcm, size_t n, uint32_t rate, uint32_t posMs) {
  size_t pos = (size_t)((uint64_t)posMs * rate / 1000);
  return raincore::openness(pcm, n, pos, rate / 20);   // 50ms
}

void drawBig(M5Canvas &dst, St s, uint32_t now, float open) {
  if (!ok) return;
  if (s != curState) {
    curState = s;
    stateAt = now;
  }
  raincore::Pose p = raincore::pose(s, now - stateAt, now, open, an);
  raincore::Surf d = surfOf(dst);
  const int bx = originX(), by = originY();
  int bob = (int)lroundf(p.bob);
  if (p.frame) {
    const raincore::Part *f = raincore::find(pk, p.frame);
    if (f) raincore::blit(d, *f, bx + f->x, by + f->y + bob);
    return;
  }
  if (const raincore::Part *b = raincore::find(pk, "body")) raincore::blit(d, *b, bx + b->x, by + b->y);
  if (strcmp(baseHead, p.head) != 0) {   // 頭の種類が変わったときだけ作り直す
    const raincore::Part *h = raincore::find(pk, p.head);
    if (!h) return;
    base.fillSprite(raincore::KEY);
    raincore::blit(surfOf(base), *h, h->x - pk.headX, h->y - pk.headY, true);
    strncpy(baseHead, p.head, 16);
  }
  memcpy(work.getBuffer(), base.getBuffer(), (size_t)pk.headW * pk.headH * 2);
  raincore::Surf w = surfOf(work);
  for (int i = 0; i < p.nl; i++)
    if (const raincore::Part *q = raincore::find(pk, p.layer[i])) raincore::blit(w, *q, q->x - pk.headX, q->y - pk.headY, true);
  if (fabsf(p.angle) < 0.3f) work.pushSprite(&dst, bx + pk.headX, by + pk.headY + bob, raincore::KEY);
  else work.pushRotateZoom(&dst, bx + pk.neckX, by + pk.neckY + bob, p.angle, 1.0f, 1.0f, raincore::KEY);
}

}  // namespace rain
