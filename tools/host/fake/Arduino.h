// 試験用の最小の Arduino.h（store.h・wifi_reason.h を PC で動かすだけ）
#pragma once
#include <cstdint>
#include <string>
#include <algorithm>
struct String : std::string {
  using std::string::operator=;
  String() = default;
  String(const char *s) : std::string(s ? s : "") {}
  String(const std::string &s) : std::string(s) {}
  unsigned length() const { return (unsigned)size(); }
  bool isEmpty() const { return empty(); }
  bool endsWith(const char *t) const { std::string v(t); return size() >= v.size() && compare(size() - v.size(), v.size(), v) == 0; }
  void remove(unsigned i) { erase(i); }
};
template <class A, class B, class C> auto constrain(A v, B lo, C hi) { return v < lo ? lo : (v > hi ? hi : v); }
