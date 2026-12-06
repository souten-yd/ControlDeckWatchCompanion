// 試験用の最小の Arduino.h（store.h・wifi_reason.h を PC で動かすだけ）
#pragma once
#include <cstdint>
#include <string>
#include <algorithm>
struct String : std::string {
  String() = default;
  String(const char *s) : std::string(s ? s : "") {}
  String(const std::string &s) : std::string(s) {}
  unsigned length() const { return (unsigned)size(); }
  bool isEmpty() const { return empty(); }
};
template <class A, class B, class C> auto constrain(A v, B lo, C hi) { return v < lo ? lo : (v > hi ? hi : v); }
