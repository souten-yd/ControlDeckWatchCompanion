// ランチャーの設定と台帳（NVS）。設計: docs/launcher-design.md 4・7・8 章
//   cdwifi : ssid / pass            Wi-Fi（ランチャーが持ち主。アプリは読むだけ）
//   cdctl  : url / key / name / tz  ControlDeck の住所・機器の鍵・名前・時差（分）
//   cdlaunch: s0〜s3 = "id|版"（面の中身）、try / ok = 起動の試行と確認、last = 最後に起動した面、
//             A_<id> = そのアプリの起動する面、stay = アプリから戻ってきた印、req = 更新を頼まれた印、
//             auto = 自動起動（1=入）、sn = 最後に時刻を合わせた epoch
//   cdcomp : 0.4.x のコンパニオンの設定。無いときだけ読んで cdwifi / cdctl へ取り込む。ランチャーで変えたら写しも書く
//            （コンパニオンが cdwifi / cdctl を読むようになるまでの移行の間だけ）。
#pragma once
#include <Arduino.h>
#include <Preferences.h>

struct Cfg {
  String ssid, pass;
  String url, key;
  String name = "StopWatch";
  int16_t tzMin = 540;
  bool autoStart = true;
  bool wifiSet() const { return ssid.length() > 0; }
  bool ready() const { return ssid.length() && url.length() && key.length(); }
};

namespace store {

inline void load(Cfg &c) {
  Preferences p;
  if (p.begin("cdwifi", true)) {
    c.ssid = p.getString("ssid", "");
    c.pass = p.getString("pass", "");
    p.end();
  }
  if (p.begin("cdctl", true)) {
    c.url = p.getString("url", "");
    c.key = p.getString("key", "");
    c.name = p.getString("name", "StopWatch");
    c.tzMin = p.getShort("tz", 540);
    p.end();
  }
  bool imported = false;
  if (p.begin("cdcomp", true)) {   // 0.4.x の設定（読むだけ）。共通の側が空の項目だけ取り込む
    if (c.ssid.isEmpty()) { c.ssid = p.getString("ssid", ""); c.pass = p.getString("wpass", ""); imported |= c.ssid.length() > 0; }
    if (c.url.isEmpty()) { c.url = p.getString("url", ""); imported |= c.url.length() > 0; }
    if (c.key.isEmpty()) { c.key = p.getString("key", ""); imported |= c.key.length() > 0; }
    if (c.name == "StopWatch") c.name = p.getString("name", "StopWatch");
    p.end();
  }
  if (p.begin("cdlaunch", true)) {
    c.autoStart = p.getUChar("auto", 1) != 0;
    p.end();
  }
  if (imported) {   // 1 回だけ共通の側へ書く（次からは cdwifi / cdctl が先に読まれる）
    if (p.begin("cdwifi", false)) { p.putString("ssid", c.ssid); p.putString("pass", c.pass); p.end(); }
    if (p.begin("cdctl", false)) { p.putString("url", c.url); p.putString("key", c.key); p.putString("name", c.name); p.end(); }
  }
}

inline void save(const Cfg &c) {
  Preferences p;
  if (p.begin("cdwifi", false)) { p.putString("ssid", c.ssid); p.putString("pass", c.pass); p.end(); }
  if (p.begin("cdctl", false)) {
    p.putString("url", c.url);
    p.putString("key", c.key);
    p.putString("name", c.name);
    p.putShort("tz", c.tzMin);
    p.end();
  }
  if (p.begin("cdcomp", false)) {   // 移行の間の写し（0.4.x のコンパニオンが読む）
    p.putString("ssid", c.ssid);
    p.putString("wpass", c.pass);
    p.putString("url", c.url);
    p.putString("key", c.key);
    p.putString("name", c.name);
    p.end();
  }
}

inline void saveTz(int16_t tz) {
  Preferences p;
  if (p.begin("cdctl", false)) { p.putShort("tz", tz); p.end(); }
}

inline void setAuto(bool on) {
  Preferences p;
  if (p.begin("cdlaunch", false)) { p.putUChar("auto", on ? 1 : 0); p.end(); }
}

}  // namespace store

// 台帳（cdlaunch）
namespace ledger {

inline String get(const char *k) {
  Preferences p;
  String v;
  if (p.begin("cdlaunch", true)) { v = p.getString(k, ""); p.end(); }
  return v;
}
inline void put(const char *k, const String &v) {
  Preferences p;
  if (p.begin("cdlaunch", false)) { if (v.isEmpty()) p.remove(k); else p.putString(k, v); p.end(); }
}
inline uint32_t getU(const char *k, uint32_t def = 0) {
  Preferences p;
  uint32_t v = def;
  if (p.begin("cdlaunch", true)) { v = p.getUInt(k, def); p.end(); }
  return v;
}
inline void putU(const char *k, uint32_t v) {
  Preferences p;
  if (p.begin("cdlaunch", false)) { p.putUInt(k, v); p.end(); }
}
inline String slotKey(int i) { return String("s") + i; }
inline String actKey(const String &id) { return ("A_" + id).substring(0, 15); }

// stay / req は読んだら消す（アプリから戻ってきた 1 回だけ有効）
inline bool takeFlag(const char *k) {
  Preferences p;
  bool v = false;
  if (p.begin("cdlaunch", false)) {
    v = p.getUChar(k, 0) != 0;
    if (v) p.remove(k);
    p.end();
  }
  return v;
}

// 起動の試行を記録する。アプリが confirm() で ok に同じ番号を書けば正常。
inline void noteBoot(int slot) {
  Preferences p;
  if (p.begin("cdlaunch", false)) {
    p.putUInt("try", p.getUInt("try", 0) + 1);
    p.putInt("last", slot);
    p.end();
  }
}
inline bool lastBootFailed() {
  Preferences p;
  if (!p.begin("cdlaunch", true)) return false;
  uint32_t t = p.getUInt("try", 0), ok = p.getUInt("ok", 0);
  p.end();
  return t != 0 && ok != t;
}
inline int lastSlot() {
  Preferences p;
  int v = -1;
  if (p.begin("cdlaunch", true)) { v = p.getInt("last", -1); p.end(); }
  return v;
}

}  // namespace ledger
