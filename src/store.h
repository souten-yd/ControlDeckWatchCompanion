// 設定の保存（NVS）。鍵（cdk_…）もここ。Wi-Fi のパスワードは利用者が機器のページで入れたものだけが入る。
#pragma once
#include <Arduino.h>
#include <Preferences.h>

struct Settings {
  String ssid, wifiPass;   // Wi-Fi（機器のアクセスポイントのページで利用者が入れる）
  String url;              // ControlDeck の住所（例 http://192.168.1.10:8765）。末尾の / なし
  String key;              // 機器専用の鍵（組み付けで受け取る）
  String name = "StopWatch";
  uint8_t volume = 200;    // 0〜255
  int16_t tzMin = 540;     // 時計の時差（分）。状態の応答で更新する
  // 設定アプリ（A+B 長押し）で変える項目（0.4.1）。既存の項目の保存の形は変えず、キーを足しただけ
  uint8_t bright = 4;      // 画面の明るさ 1〜5（30/60/100/140/200）
  uint16_t dimSec = 12;    // 操作が無くて暗くなるまでの秒
  uint16_t sleepSec = 45;  // 操作が無くて画面を消すまでの秒
  // 相棒（0.5.0）。rain: 0 なし・1 レイン・2 kizuna（0.5.3 から。既定は kizuna）。talkView: 0 文字・1 相棒（会話の画面）
  uint8_t rain = 2;
  uint8_t talkView = 1;
  bool ready() const { return ssid.length() && url.length() && key.length(); }
};

namespace store {
inline Preferences &prefs() {
  static Preferences p;
  return p;
}
// Wi-Fi・ControlDeck の住所・鍵・名前・時差は、ランチャーと共有する NVS `cdwifi`（ssid / pass）・`cdctl`（url / key / name / tz）を先に読み、
// 無い項目は 0.4.x の `cdcomp` から読む。
// 書くとき: 単体のビルドは両方へ書く。ランチャー入り（CDC_LAUNCHER）は Wi-Fi を書かない（0.5.6）。
//   Wi-Fi の正本はランチャーの cdwifi 1 つ。変えるのはランチャー（ControlDeck の「USB でつないで登録」の prov）だけで、
//   アプリは読むだけ。こうすると USB の登録 1 回で全アプリの Wi-Fi が直り、アプリが起動時に読んだ古い値で上書きすることもない。
inline void load(Settings &s) {
  auto &p = prefs();
  p.begin("cdcomp", true);
  s.ssid = p.getString("ssid", "");
  s.wifiPass = p.getString("wpass", "");
  s.url = p.getString("url", "");
  s.key = p.getString("key", "");
  s.name = p.getString("name", "StopWatch");
  s.volume = p.getUChar("vol", 200);
  s.tzMin = p.getShort("tz", 540);
  s.bright = constrain(p.getUChar("bri", 4), 1, 5);
  s.dimSec = constrain(p.getUShort("dim", 12), 3, 600);
  s.sleepSec = constrain(p.getUShort("slp", 45), s.dimSec + 5, 900);
  // 0.5.3: キー "buddy"（0 なし・1 レイン・2 kizuna）。無い（0.5.2 まで）ときは、「なし」にしていた人はそのまま、それ以外は新しい既定の kizuna
  s.rain = p.isKey("buddy") ? constrain(p.getUChar("buddy", 2), 0, 2) : (p.getUChar("rain", 1) ? 2 : 0);
  s.talkView = p.getUChar("tview", 1) ? 1 : 0;
  p.end();
  if (p.begin("cdwifi", true)) {   // 共通の側に値があれば、そちらを使う
    String v = p.getString("ssid", "");
    if (v.length()) {
      s.ssid = v;
      s.wifiPass = p.getString("pass", "");
    }
    p.end();
  }
  if (p.begin("cdctl", true)) {
    String v = p.getString("url", "");
    if (v.length()) s.url = v;
    v = p.getString("key", "");
    if (v.length()) s.key = v;
    v = p.getString("name", "");
    if (v.length()) s.name = v;
    if (p.isKey("tz")) s.tzMin = p.getShort("tz", s.tzMin);
    p.end();
  }
}
inline void save(const Settings &s) {
  auto &p = prefs();
  p.begin("cdcomp", false);
#ifndef CDC_LAUNCHER
  p.putString("ssid", s.ssid);
  p.putString("wpass", s.wifiPass);
#endif
  p.putString("url", s.url);
  p.putString("key", s.key);
  p.putString("name", s.name);
  p.putUChar("vol", s.volume);
  p.putShort("tz", s.tzMin);
  p.putUChar("bri", s.bright);
  p.putUShort("dim", s.dimSec);
  p.putUShort("slp", s.sleepSec);
  p.putUChar("rain", s.rain ? 1 : 0);   // 0.5.2 以前へ戻したとき用
  p.putUChar("buddy", s.rain);
  p.putUChar("tview", s.talkView);
  p.end();
#ifndef CDC_LAUNCHER
  if (p.begin("cdwifi", false)) {
    p.putString("ssid", s.ssid);
    p.putString("pass", s.wifiPass);
    p.end();
  }
#endif
  if (p.begin("cdctl", false)) {
    p.putString("url", s.url);
    p.putString("key", s.key);
    p.putString("name", s.name);
    p.putShort("tz", s.tzMin);
    p.end();
  }
}
inline void clearKey(Settings &s) {
  s.key = "";
  save(s);
}
}  // namespace store
