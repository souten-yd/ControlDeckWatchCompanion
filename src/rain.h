// 相棒（レイン・kizuna）の描画（M5GFX）。核は rain_core.h。束は rain.pack をファームに埋め込んである（board_build.embed_files）。
#pragma once
#include <M5Unified.h>
#include "rain_core.h"

namespace rain {
using raincore::St;

bool begin();    // 束を読み、頭用のスプライトを PSRAM に取る。false なら相棒は出さない（文字の画面になる）
bool ready();
void select(int which);   // 設定の「相棒」: 1 レイン・2 kizuna・3 こむぎ・4 もじゃまる・5 くるり（0 は呼ばない。出さないときは ready を使わない）
// dst（466 角）に相棒を描く。背景は塗らない。open は読み上げの口の開き（0..1）
void drawBig(M5Canvas &dst, St s, uint32_t now, float open = 0);
// 今のまばたきの状態。待ち受けは、これが変わったときだけ描き直す
bool eyesClosed(uint32_t now);
// 読み上げの PCM（rate Hz）の posMs の付近の口の開き（0..1）
float openness(const int16_t *pcm, size_t n, uint32_t rate, uint32_t posMs);
// 相棒の大きさと置き場所（O の左上の画面座標）
int originX();
int originY();
int procKind();   // 手続きの絵の種類（3 こむぎ・4 もじゃまる・5 くるり）
}  // namespace rain
