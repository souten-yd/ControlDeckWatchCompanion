#include "ConversationVad.h"
#include <array>
#include <cassert>
int main() {
  using V = conversation::Vad;
  using E = V::Event;
  std::array<int16_t, 1024> quiet{}, voice{};
  voice.fill(-1500);
  V vad;
  assert(vad.observe(voice.data(), voice.size()) == E::Wait);
  assert(vad.observe(quiet.data(), quiet.size()) == E::Wait);
  assert(vad.observe(voice.data(), voice.size()) == E::Wait);
  assert(vad.observe(voice.data(), voice.size()) == E::Wait);
  assert(vad.observe(voice.data(), voice.size()) == E::Start);
  for (unsigned i = 1; i < V::trailing; ++i) assert(vad.observe(quiet.data(), quiet.size()) == E::Voice);
  assert(vad.observe(voice.data(), voice.size()) == E::Voice);
  for (unsigned i = 1; i < V::trailing; ++i) assert(vad.observe(quiet.data(), quiet.size()) == E::Voice);
  assert(vad.observe(quiet.data(), quiet.size()) == E::End);
  V idle;
  for (unsigned i = 1; i < V::quietLimit; ++i) assert(idle.observe(quiet.data(), quiet.size()) == E::Wait);
  assert(idle.observe(quiet.data(), quiet.size()) == E::IdleTimeout);
}
