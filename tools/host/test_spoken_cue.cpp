// g++ -std=c++17 -Wall -Wextra -Werror -Isrc tools/host/test_spoken_cue.cpp -o /tmp/test-spoken-cue
#include "spoken_cue.h"
#include <cassert>

int main() {
  int16_t pcm[] = {0, 127, -128, 160, 0};
  spoken::Cue cue;
  assert(!cue.visible(100, false));             // fetch only, no accepted audio
  cue.start(pcm, 5, 10, 100);
  assert(!cue.visible(169, true));              // estimated output lead
  assert(!cue.visible(369, true));              // leading silence
  assert(cue.visible(370, true));
  assert(cue.progress(370) == 0);
  assert(cue.visible(600, true));
  assert(!cue.visible(670, true));               // segment duration bound
  assert(!cue.visible(450, false));              // stopped or next download stalled
  cue = {};
  assert(!cue.visible(500, true));               // prior text cannot reappear
  cue.start(pcm, 2, 10, 0);
  assert(!cue.visible(200, true));               // inaudible segment
  cue.start(pcm, 5, 10, UINT32_MAX - 99);
  assert(cue.visible(170, true));               // millis wraparound
}
