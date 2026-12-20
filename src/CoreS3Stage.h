#pragma once
#include "Board.h"
#include "mascot.h"

// Home, single-turn and continuous conversation use the same physical stage.
namespace cores3stage {
template<class G>
void draw(G& g, raincore::St state, uint32_t now, float mouth, bool blink, int kind=3) {
  using namespace board::landscape;
  using raincore::St;
  uint16_t halo = 0x35CE;
  switch (state) {
    case St::Rec: halo = 0xFDD1; break;
    case St::Think: case St::Asr: halo = 0xAEBF; break;
    case St::Speak: case St::Happy: halo = 0x561D; break;
    case St::Error: halo = 0xFB70; break;
    case St::Approve: case St::Notify: halo = 0xFE07; break;
    default: break;
  }
  g.fillCircle(stageX, stageY, stageRadius, 0x212D);
  g.drawCircle(stageX, stageY, stageRadius, halo);
  if (kind == 4)
    mascot_moja::drawAt(g, mascotSize, stageX, stageY - 8, state, now, mouth, blink);
  else if (kind == 5)
    mascot_kururi::drawAt(g, mascotSize, stageX, stageY - 8, state, now, mouth, blink);
  else mascot::drawAt(g, mascotSize, stageX, stageY - 8, state, now, mouth, blink, true);
}
}  // namespace cores3stage
