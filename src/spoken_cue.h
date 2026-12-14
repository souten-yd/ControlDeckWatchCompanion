#pragma once
#include <stddef.h>
#include <stdint.h>

namespace spoken {
struct Cue {
  uint32_t queuedAt = 0, onsetMs = 0, lengthMs = 0;
  bool content = false;
  void start(const int16_t *pcm, size_t n, uint32_t hz, uint32_t now) {
    *this = {};
    if (!pcm || !hz || !n) return;
    queuedAt = now;
    lengthMs = (uint64_t(n) * 1000 + hz - 1) / hz;
    // Skip digital silence and very low level noise, not merely network wait.
    size_t i = 0;
    while (i < n && pcm[i] < 128 && pcm[i] > -128) ++i;
    content = i < n;
    onsetMs = uint64_t(i) * 1000 / hz;
  }
  // The speaker API exposes queue occupancy, not a DAC clock. Allow the same
  // 70-ms output latency as the existing mouth animation.
  uint32_t position(uint32_t now) const {
    const uint32_t elapsed = now - queuedAt;
    return elapsed > 70 ? elapsed - 70 : 0;
  }
  bool visible(uint32_t now, bool speakerPlaying) const {
    return content && speakerPlaying && now - queuedAt >= 70 &&
           position(now) >= onsetMs && position(now) < lengthMs;
  }
  float progress(uint32_t now) const {
    return lengthMs > onsetMs ? float(position(now) - onsetMs) / float(lengthMs - onsetMs) : 0;
  }
};
}
