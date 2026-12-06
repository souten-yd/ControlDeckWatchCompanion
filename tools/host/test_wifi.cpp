// Wi-Fi の設定の持ち方と、切れた理由の言葉の試験（0.5.6）。PC で動かす:
//   g++ -std=c++17 -Itools/host/fake -Isrc tools/host/test_wifi.cpp -o /tmp/t && /tmp/t                 （単体のビルド）
//   g++ -std=c++17 -DCDC_LAUNCHER=1 -Itools/host/fake -Isrc tools/host/test_wifi.cpp -o /tmp/t && /tmp/t （ランチャー入り）
// 目的と根拠:
//  1. ランチャー入りのコンパニオンは Wi-Fi（cdwifi・cdcomp の ssid/wpass）を書かない。Wi-Fi の正本はランチャーの cdwifi 1 つで、
//     ControlDeck の USB 登録（prov）1 回で全アプリが直るようにする（2026-12-06 利用者の不具合の切り分けで決めた方針）。
//  2. 読むときは cdwifi が cdcomp より先（USB 登録で直した値が、古い写しに負けない）。
//  3. reason 15 を「パスワード違い」と決めつけない（同じパスワードで前日につながっていた機器で 15 が続いた）。
#include <cassert>
#include <cstdio>
#include <cstring>
#include "store.h"
#include "wifi_reason.h"

static void reset() { FakeNvs::db().clear(); FakeNvs::writes().clear(); }

static void readsLauncherWifiFirst() {
  reset();
  FakeNvs::db()["cdcomp"] = {{"ssid", "old"}, {"wpass", "oldpass"}, {"url", "http://a"}, {"key", "k1"}};
  FakeNvs::db()["cdwifi"] = {{"ssid", "home"}, {"pass", "newpass"}};
  Settings s;
  store::load(s);
  assert(s.ssid == "home" && s.wifiPass == "newpass");
  assert(s.url == "http://a" && s.key == "k1");   // cdctl が無ければ cdcomp
}

static void saveDoesNotTouchWifiUnderLauncher() {
  reset();
  FakeNvs::db()["cdwifi"] = {{"ssid", "home"}, {"pass", "newpass"}};
  Settings s;
  store::load(s);
  s.wifiPass = "stale";   // アプリが古い値を持っていても
  s.volume = 10;
  store::save(s);
#ifdef CDC_LAUNCHER
  assert(FakeNvs::db()["cdwifi"]["pass"] == "newpass");
  assert(FakeNvs::writes().count("cdwifi/ssid") == 0 && FakeNvs::writes().count("cdwifi/pass") == 0);
  assert(FakeNvs::writes().count("cdcomp/ssid") == 0 && FakeNvs::writes().count("cdcomp/wpass") == 0);
  assert(FakeNvs::db()["cdcomp"]["vol"] == "10");   // ほかの設定は今までどおり保存する
#else
  assert(FakeNvs::db()["cdwifi"]["pass"] == "stale");   // 単体のビルドは自分が Wi-Fi の持ち主
  assert(FakeNvs::db()["cdcomp"]["wpass"] == "stale");
#endif
}

static void clearKeyKeepsWifi() {
  reset();
  FakeNvs::db()["cdwifi"] = {{"ssid", "home"}, {"pass", "p"}};
  FakeNvs::db()["cdctl"] = {{"url", "http://a"}, {"key", "k"}};
  Settings s;
  store::load(s);
  store::clearKey(s);   // 登録（鍵）を消しても Wi-Fi は残る
  assert(FakeNvs::db()["cdwifi"]["ssid"] == "home" && FakeNvs::db()["cdwifi"]["pass"] == "p");
  assert(FakeNvs::db()["cdctl"]["key"] == "");
}

static void reasonWords() {
  using wifireason::ja;
  wifireason::Survey none;   // 未調査
  assert(strcmp(ja(15, none), "パスワード違いか電波") == 0);
  assert(strcmp(ja(202, none), "パスワード違い") == 0);
  wifireason::Survey two; two.same = 2; two.bestRssi = -50;
  assert(strcmp(ja(15, two), "同じ名前の Wi-Fi が複数") == 0);
  wifireason::Survey weak; weak.same = 1; weak.bestRssi = -86;
  assert(strcmp(ja(15, weak), "電波が弱い") == 0);
  wifireason::Survey gone; gone.same = 0;
  assert(strcmp(ja(15, gone), "Wi-Fi が見つからない") == 0);
  assert(strcmp(ja(8, two), "") == 0);
  assert(strcmp(ja(201, none), "Wi-Fi が見つからない") == 0);
}

int main() {
  readsLauncherWifiFirst();
  saveDoesNotTouchWifiUnderLauncher();
  clearKeyKeepsWifi();
  reasonWords();
#ifdef CDC_LAUNCHER
  puts("ok (launcher)");
#else
  puts("ok (standalone)");
#endif
  return 0;
}
