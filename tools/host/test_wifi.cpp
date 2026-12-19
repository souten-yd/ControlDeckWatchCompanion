// 設定の持ち方と、Wi-Fi の切れた理由の言葉の試験。PC で動かす:
//   g++ -std=c++17 -Wall -Itools/host/fake -Isrc -Ishim tools/host/test_wifi.cpp -o /tmp/t && /tmp/t
// 目的と根拠:
//  1. Wi-Fi（cdwifi）と ControlDeck の住所・鍵（cdctl）は OS の持ち物で、アプリは読むだけ（M5BootLoader AGENTS.md 3 章 6）。
//     何を保存しても cdwifi・cdctl・古い cdcomp へ 1 回も書かないこと。
//  2. 自分の設定は名前空間 `companion`（＝ id。3 章 5）。0.5.x の `cdcomp` の値は 1 回だけ引き継ぎ、Wi-Fi・鍵は写さない。
//  3. 予備の Wi-Fi（ssid2）は、つながらなかったら次の試しで替える（net.h の nextWifi）。予備が無ければ替えない。
//  4. reason 15 を「パスワード違い」と決めつけない（同じパスワードで前日につながっていた機器で 15 が続いた。2026-12-06）。
#include <cassert>
#include <cstdio>
#include <cstring>
#include "store.h"
#include "wifi_pick.h"
#include "wifi_reason.h"

static void reset() { FakeNvs::db().clear(); FakeNvs::writes().clear(); }
static int writesTo(const char *ns) {
  int n = 0;
  for (auto &kv : FakeNvs::writes())
    if (kv.first.rfind(std::string(ns) + "/", 0) == 0) n += kv.second;
  return n;
}

static void readsOsRegistration() {
  reset();
  FakeNvs::db()["cdcomp"] = {{"ssid", "old"}, {"wpass", "oldpass"}, {"url", "http://old"}, {"key", "k0"}};
  FakeNvs::db()["cdwifi"] = {{"ssid", "home"}, {"pass", "newpass"}, {"ssid2", "away"}, {"pass2", "p2"}};
  FakeNvs::db()["cdctl"] = {{"url", "http://a/"}, {"key", "k1"}, {"name", "腕"}};
  Settings s;
  store::load(s);
  assert(s.ssid == "home" && s.wifiPass == "newpass" && s.ssid2 == "away" && s.wifiPass2 == "p2");
  assert(s.url == "http://a" && s.key == "k1" && s.name == "腕");   // 末尾の / は落とす
  assert(s.ready());
}

static void notRegisteredIsNotReady() {
  reset();
  FakeNvs::db()["cdcomp"] = {{"ssid", "old"}, {"wpass", "oldpass"}, {"url", "http://old"}, {"key", "k0"}, {"vol", "90"}};
  Settings s;
  store::load(s);
  assert(!s.ready());            // 古い cdcomp の Wi-Fi・鍵は使わない（OS の登録だけが正本）
  assert(s.volume == 90);        // 設定は引き継ぐ
}

static void neverWritesOsNamespaces() {
  reset();
  FakeNvs::db()["cdwifi"] = {{"ssid", "home"}, {"pass", "newpass"}};
  FakeNvs::db()["cdctl"] = {{"url", "http://a"}, {"key", "k"}, {"tz", "0"}};
  Settings s;
  store::load(s);
  s.wifiPass = "stale";
  s.key = "";
  s.volume = 10;
  s.tzMin = 540;
  store::save(s);
  assert(writesTo("cdwifi") == 0 && writesTo("cdctl") == 0 && writesTo("cdcomp") == 0);
  assert(FakeNvs::db()["cdwifi"]["pass"] == "newpass" && FakeNvs::db()["cdctl"]["key"] == "k");
  assert(FakeNvs::db()["companion"]["vol"] == "10");
  assert(FakeNvs::db()["companion"].count("ssid") == 0 && FakeNvs::db()["companion"].count("key") == 0);
  Settings t;
  store::load(t);
  assert(t.volume == 10 && t.tzMin == 540);   // 時差は自分の保存が OS の値に勝つ
}

static void migratesOldSettingsOnce() {
  reset();
  FakeNvs::db()["cdcomp"] = {{"vol", "140"}, {"bri", "2"}, {"dim", "30"}, {"slp", "63"}, {"rain", "0"}, {"tview", "0"}, {"tz", "-300"}, {"key", "k0"}};
  Settings s;
  store::load(s);
  assert(s.volume == 140 && s.bright == 2 && s.dimSec == 30 && s.sleepSec == 63 && s.rain == 0 && s.talkView == 0 && s.tzMin == -300);
  auto &n = FakeNvs::db()["companion"];
  assert(n["vol"] == "140" && n["buddy"] == "0" && n.count("key") == 0 && n.count("rain") == 0);
  FakeNvs::db()["cdcomp"]["vol"] = "40";   // 写した後は古い方を見ない
  Settings t;
  store::load(t);
  assert(t.volume == 140);
  assert(writesTo("cdcomp") == 0);
}

static void defaultsWhenEmpty() {
  reset();
  Settings s;
  store::load(s);
  assert(s.volume == 200 && s.bright == 4 && s.rain == 3 && s.talkView == 1 && s.tzMin == 540 && !s.ready());
  assert(writesTo("companion") == 0);   // 読んだだけでは書かない
}

static void preservesSavedMascotChoices() {
  for (unsigned choice = 0; choice <= 5; ++choice) {
    reset();
    FakeNvs::db()["companion"] = {{"vol", "200"}, {"buddy", std::to_string(choice)}};
    Settings s;
    store::load(s);
    assert(s.rain == choice);
    assert(writesTo("companion") == 0);
  }
}

static void clampsUnknownMascotChoice() {
  reset();
  FakeNvs::db()["companion"] = {{"vol", "200"}, {"buddy", "9"}};
  Settings s;
  store::load(s);
  assert(s.rain == 5);   // 範囲の外は最大（くるり）に丸める
}

static void wifiPick() {
  using wifipick::next;
  assert(next(false, 0) == 0);   // 予備が無ければ替えない
  assert(next(true, 0) == 1 && next(true, 1) == 0);
  assert(next(false, 1) == 0);   // 予備が消えたらプライマリへ戻す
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
  readsOsRegistration();
  notRegisteredIsNotReady();
  neverWritesOsNamespaces();
  migratesOldSettingsOnce();
  defaultsWhenEmpty();
  preservesSavedMascotChoices();
  clampsUnknownMascotChoice();
  wifiPick();
  reasonWords();
  puts("ok");
  return 0;
}
