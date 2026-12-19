// 設定の保存（NVS）。
// - 自分の設定（音量・明るさ・暗くなるまで・相棒・時差）は名前空間 `companion`（＝アプリの id。M5OS の決まり）に置く。
//   0.5.x までの `cdcomp` に値があれば、初めて読むときに 1 回だけ写す（cdcomp は消さない・以後は読まない）。
// - Wi-Fi（cdwifi）と ControlDeck の住所・鍵・名前（cdctl）は OS の持ち物。shim（launcher_env.h）で読むだけで、書かない・ログに出さない。
//   変えるのは OS のホームの USB の登録（ControlDeck の「USB でつないで登録」）だけ。
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "launcher_env.h"

struct Settings {
  String ssid, wifiPass;     // Wi-Fi（OS の cdwifi。読むだけ）
  String ssid2, wifiPass2;   // 予備の Wi-Fi（無ければ空）
  String url;                // ControlDeck の住所（OS の cdctl。末尾の / なし）
  String key;                // 機器専用の鍵（OS の cdctl）
  String name = "StopWatch";
  uint8_t volume = 200;    // 0〜255
  int16_t tzMin = 540;     // 時計の時差（分）。状態の応答で更新する
  uint8_t bright = 4;      // 画面の明るさ 1〜5（30/60/100/140/200）
  uint16_t dimSec = 12;    // 操作が無くて暗くなるまでの秒
  uint16_t sleepSec = 45;  // 操作が無くて画面を消すまでの秒
  // 相棒。rain: 0 なし・1 レイン・2 kizuna・3 こむぎ（新規の既定）・4 もじゃまる・5 くるり。talkView: 0 文字・1 相棒（会話の画面）
  uint8_t rain = 3;
  uint8_t talkView = 1;
  bool ready() const { return ssid.length() && url.length() && key.length(); }
};

namespace store {
constexpr const char *NS = "companion";    // 自分の名前空間（＝ id）
constexpr const char *NS_OLD = "cdcomp";   // 0.5.x まで

inline void save(const Settings &s);

// 自分の設定を 1 つの名前空間から読む（無い鍵は既定の値）
inline void readOwn(Preferences &p, Settings &s, bool old) {
  s.volume = p.getUChar("vol", 200);
  if (p.isKey("tz")) s.tzMin = p.getShort("tz", 540);
  s.bright = constrain(p.getUChar("bri", 4), 1, 5);
  s.dimSec = constrain(p.getUShort("dim", 12), 3, 600);
  s.sleepSec = constrain(p.getUShort("slp", 45), s.dimSec + 5, 900);
  // 鍵 "buddy"（0 なし・1 レイン・2 kizuna・3 こむぎ・4 もじゃまる・5 くるり）。0.5.2 までの cdcomp は "rain"（0/1）だけ: 「なし」の人はそのまま、それ以外は kizuna
  if (p.isKey("buddy")) s.rain = constrain(p.getUChar("buddy", 3), 0, 5);
  else if (old && p.isKey("rain")) s.rain = p.getUChar("rain", 1) ? 2 : 0;
  s.talkView = p.getUChar("tview", 1) ? 1 : 0;
}

inline void load(Settings &s) {
  // OS の登録（読むだけ）。時差は OS が持っていれば初めの値に使い、自分の保存があればそちらが勝つ
  launcher::Net n = launcher::readNet();
  s.ssid = n.ssid;
  s.wifiPass = n.pass;
  s.ssid2 = n.ssid2;
  s.wifiPass2 = n.pass2;
  s.url = n.url;
  while (s.url.endsWith("/")) s.url.remove(s.url.length() - 1);
  s.key = n.key;
  Preferences p;
  if (p.begin("cdctl", true)) {
    String v = p.getString("name", "");
    if (v.length()) s.name = v;
    if (p.isKey("tz")) s.tzMin = p.getShort("tz", s.tzMin);
    p.end();
  }
  bool have = false;
  if (p.begin(NS, true)) {
    have = p.isKey("vol");
    if (have) readOwn(p, s, false);
    p.end();
  }
  if (have) return;
  bool old = false;
  if (p.begin(NS_OLD, true)) {   // 0.5.x の設定を 1 回だけ引き継ぐ
    old = p.isKey("vol");
    if (old) readOwn(p, s, true);
    p.end();
  }
  if (old) save(s);
}

// 書くのは自分の名前空間だけ（Wi-Fi・住所・鍵は書かない）
inline void save(const Settings &s) {
  Preferences p;
  if (!p.begin(NS, false)) return;
  p.putUChar("vol", s.volume);
  p.putShort("tz", s.tzMin);
  p.putUChar("bri", s.bright);
  p.putUShort("dim", s.dimSec);
  p.putUShort("slp", s.sleepSec);
  p.putUChar("buddy", s.rain);
  p.putUChar("tview", s.talkView);
  p.end();
}
}  // namespace store
