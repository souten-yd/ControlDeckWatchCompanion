#include "rain.h"
#include "mascot.h"
#include <esp_heap_caps.h>
#include <new>

extern const uint8_t rain_pack_start[] asm("_binary_assets_companions_rain_rain_pack_start");
extern const uint8_t rain_pack_end[] asm("_binary_assets_companions_rain_rain_pack_end");
extern const uint8_t kizuna_pack_start[] asm("_binary_assets_companions_kizuna_kizuna_pack_start");
extern const uint8_t kizuna_pack_end[] asm("_binary_assets_companions_kizuna_kizuna_pack_end");

namespace rain {
namespace {
// 相棒 1 人ぶんの束・動き・頭用のスプライト。レイン（0）と kizuna（1）の 2 人ぶんを持ち、select で描く方を決める
struct Buddy {
  raincore::Pack pk;
  raincore::Anim an;
  bool ok = false;
  M5Canvas base{&M5.Display}, work{&M5.Display};   // 頭だけ（抜き色の地）。base は頭 1 枚、work は base に目・眉・口を重ねたもの
  char baseHead[17] = "";
  St curState = St::Idle;
  uint32_t stateAt = 0;
};
// 2 人ぶん（6.2KB）は begin() で PSRAM に取る。静的な配列にしない理由:
//  - 大きな静的な配列を置かない（M5BootLoader AGENTS.md 3 章 2）。
//  - 静的な配列の初期化（構築子を順に呼ぶ輪）を、コンパイラが「配列の途中を指す番地」で回し、輪の終わりの番地が .bss の外（_end+0x900）になった。
//    M5OS の ELF の読み手は、読み込んだ節の外を指す再配置（R_XTENSA_RELATIVE）を直せず、起動の前に止まる（0.6.0 の実機: Can't map relative address 0x18386c）。
Buddy *B = nullptr;
int cur = 2;   // 描く相棒（0 レイン・1 kizuna・2 手続きの絵）
int proc = 3;  // 手続きの絵の種類（3 こむぎ・4 もじゃまる・5 くるり。cfg.rain と同じ番号）
constexpr int TOP = 40;   // O の上端の画面 y

raincore::Surf surfOf(M5Canvas &c) { return {(uint16_t *)c.getBuffer(), (int)c.width(), (int)c.height()}; }

bool load(Buddy &b, const uint8_t *s, const uint8_t *e) {
  if (b.ok) return true;
  if (!raincore::parse(b.pk, s, (size_t)(e - s))) return false;
  for (auto *c : {&b.base, &b.work}) {
    c->setColorDepth(16);
    c->setPsram(true);
    if (!c->createSprite(b.pk.headW, b.pk.headH)) return false;
  }
  if (!b.pk.kz) b.work.setPivot(b.pk.neckX - b.pk.headX, b.pk.neckY - b.pk.headY);
  b.ok = true;
  return true;
}
}  // namespace

int originX() { return cur == 2 ? 78 : B ? (466 - B[cur].pk.ow) / 2 : 0; }
int originY() { return TOP; }
int procKind() { return proc; }

bool begin() { return true; }  // Komugi needs no sprite pack or extra allocation.

void select(int which) {
  cur = which >= 3 ? 2 : which == 1 ? 0 : 1;
  if (which >= 3) proc = which;
  if (cur == 2 || which == 0) return;
  if (!B) {
    void *m = heap_caps_malloc(sizeof(Buddy) * 2, MALLOC_CAP_SPIRAM);
    if (!m) m = malloc(sizeof(Buddy) * 2);
    if (!m) return;
    B = (Buddy *)m;
    new (&B[0]) Buddy();
    new (&B[1]) Buddy();
  }
  if (cur == 0) load(B[0], rain_pack_start, rain_pack_end);
  else load(B[1], kizuna_pack_start, kizuna_pack_end);
}

bool ready() { return cur == 2 || (B && B[cur].ok); }

bool eyesClosed(uint32_t now) { return cur == 2 ? now % 4600 < 130 : B && B[cur].an.blinking(now); }

float openness(const int16_t *pcm, size_t n, uint32_t rate, uint32_t posMs) {
  size_t pos = (size_t)((uint64_t)posMs * rate / 1000);
  return raincore::openness(pcm, n, pos, rate / 20);   // 50ms
}

void drawBig(M5Canvas &dst, St s, uint32_t now, float open) {
  if (cur == 2) {
    mascot::drawKind(dst, proc, dst.width(), dst.height(), s, now, open, eyesClosed(now));
    return;
  }
  if (!B) return;
  Buddy &b = B[cur];
  if (!b.ok) return;
  if (s != b.curState) {
    b.curState = s;
    b.stateAt = now;
  }
  raincore::Pose p = b.pk.kz ? raincore::pose_kz(s, now - b.stateAt, now, open, b.an) : raincore::pose(s, now - b.stateAt, now, open, b.an);
  raincore::Surf d = surfOf(dst);
  const int bx = originX(), by = originY();
  int bob = (int)lroundf(p.bob);
  if (p.frame) {
    const raincore::Part *f = raincore::find(b.pk, p.frame);
    if (f) raincore::blit(d, *f, bx + f->x, by + f->y + bob);
    return;
  }
  if (const raincore::Part *bd = raincore::find(b.pk, "body")) raincore::blit(d, *bd, bx + bd->x, by + bd->y + (b.pk.kz ? bob : 0));
  if (strcmp(b.baseHead, p.head) != 0) {   // 頭の種類が変わったときだけ作り直す
    const raincore::Part *h = raincore::find(b.pk, p.head);
    if (!h) return;
    b.base.fillSprite(raincore::KEY);
    raincore::blit(surfOf(b.base), *h, h->x - b.pk.headX, h->y - b.pk.headY, true);
    strncpy(b.baseHead, p.head, 16);
  }
  memcpy(b.work.getBuffer(), b.base.getBuffer(), (size_t)b.pk.headW * b.pk.headH * 2);
  raincore::Surf w = surfOf(b.work);
  for (int i = 0; i < p.nl; i++)
    if (const raincore::Part *q = raincore::find(b.pk, p.layer[i])) raincore::blit(w, *q, q->x - b.pk.headX, q->y - b.pk.headY, true);
  if (b.pk.kz) {   // 首の線を軸にずらして傾ける（体と同じ上下のゆれ）
    raincore::shear_blit(d, w, bx + b.pk.headX, by + b.pk.headY + bob, p.lean);
    return;
  }
  if (fabsf(p.angle) < 0.3f) b.work.pushSprite(&dst, bx + b.pk.headX, by + b.pk.headY + bob, raincore::KEY);
  else b.work.pushRotateZoom(&dst, bx + b.pk.neckX, by + b.pk.neckY + bob, p.angle, 1.0f, 1.0f, raincore::KEY);
}

}  // namespace rain
