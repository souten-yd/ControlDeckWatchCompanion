// 試験用の Preferences（名前空間ごとの値を表に持ち、書いた回数を数える）
#pragma once
#include <map>
#include <string>
#include "Arduino.h"
struct FakeNvs {
  static std::map<std::string, std::map<std::string, std::string>> &db() { static std::map<std::string, std::map<std::string, std::string>> d; return d; }
  static std::map<std::string, int> &writes() { static std::map<std::string, int> w; return w; }   // "ns/key" → 書いた回数
};
class Preferences {
  std::string ns_;
  bool open_ = false;
 public:
  bool begin(const char *ns, bool ro = false) { ns_ = ns; open_ = true; (void)ro; return true; }
  void end() { open_ = false; }
  bool isKey(const char *k) { auto &m = FakeNvs::db()[ns_]; return m.count(k) > 0; }
  String getString(const char *k, const String &d = String()) { auto &m = FakeNvs::db()[ns_]; return m.count(k) ? String(m[k]) : d; }
  size_t putString(const char *k, const String &v) { FakeNvs::db()[ns_][k] = v; FakeNvs::writes()[ns_ + "/" + k]++; return v.size(); }
  template <class T> T getNum(const char *k, T d) { auto &m = FakeNvs::db()[ns_]; return m.count(k) ? (T)std::stol(m[k]) : d; }
  template <class T> size_t putNum(const char *k, T v) { FakeNvs::db()[ns_][k] = std::to_string((long)v); FakeNvs::writes()[ns_ + "/" + k]++; return sizeof(T); }
  uint8_t getUChar(const char *k, uint8_t d = 0) { return getNum<uint8_t>(k, d); }
  size_t putUChar(const char *k, uint8_t v) { return putNum(k, v); }
  int16_t getShort(const char *k, int16_t d = 0) { return getNum<int16_t>(k, d); }
  size_t putShort(const char *k, int16_t v) { return putNum(k, v); }
  uint16_t getUShort(const char *k, uint16_t d = 0) { return getNum<uint16_t>(k, d); }
  size_t putUShort(const char *k, uint16_t v) { return putNum(k, v); }
};
