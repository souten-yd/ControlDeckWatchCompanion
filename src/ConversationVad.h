#pragma once
#include <stddef.h>
#include <stdint.h>
// Fixed-length 16 kHz / 1024-sample blocks. Persistent noise below the
// calibrated floor isn't speech, nor is a one/two-block click.
namespace conversation {
class Vad {
 public:
  static constexpr unsigned quietLimit = 470;  // ~30s without speech: close mic
  static constexpr unsigned trailing = 12;     // ~0.77s of silence ends a turn
  enum class Event { Wait, Start, Voice, End, IdleTimeout };
  Event observe(const int16_t* block, size_t n) {
    uint32_t sum = 0;
    for (size_t i = 0; i < n; ++i) {
      const int32_t x = block[i];
      sum += x < 0 ? -x : x;
    }
    const uint32_t mean = n ? sum / n : 0;
    const uint32_t threshold = floor_ * 3 > 220 ? floor_ * 3 : 220;
    const bool loud = mean >= threshold;
    if (!started_) {
      if (++waited_ >= quietLimit) return Event::IdleTimeout;
      if (!loud) {
        high_ = 0;
        floor_ = (floor_ * 15 + mean) / 16;
      } else if (++high_ >= 3) {
        started_ = true;
        return Event::Start;
      }
      return Event::Wait;
    }
    if (loud) quiet_ = 0;
    else if (++quiet_ >= trailing) return Event::End;
    return Event::Voice;
  }
 private:
  uint32_t floor_ = 64;
  unsigned waited_ = 0, high_ = 0, quiet_ = 0;
  bool started_ = false;
};
}
