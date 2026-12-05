// ControlDeck StopWatch ランチャー（最小の BIOS）の試作。設計: docs/launcher-design.md
// 役目: アプリの一覧（ota 区画の中身を読む）→ 選んで起動 / Wi-Fi の設定の共有 / アプリを入れる / 診断。
// 試作の範囲: ビルドが通るところまで。実機では未確認（時計へ書き込まない約束の調査）。
#include <M5Unified.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_system.h>
#include <vector>
#include "installer.h"
#include "../shim/launcher_shim.h"

namespace {
constexpr int W = 466, CX = 233;

struct Slot {
  const esp_partition_t *part = nullptr;
  bool valid = false;        // 先頭が 0xE9 で、アプリの記述（esp_app_desc_t）が読める
  char name[32] = "";
  char version[32] = "";
  bool bootable() const { return part && valid; }
};
std::vector<Slot> slots;
M5Canvas cv(&M5.Display);
enum class Screen { Home, Diag, Wifi } screen = Screen::Home;
int cursor = 0;

void scanSlots() {
  slots.clear();
  Preferences nvs;
  nvs.begin("cdlaunch", true);
  for (int i = 0; i < 4; i++) {
    Slot s;
    s.part = esp_partition_find_first(ESP_PARTITION_TYPE_APP, (esp_partition_subtype_t)(ESP_PARTITION_SUBTYPE_APP_OTA_MIN + i), nullptr);
    if (s.part) {
      esp_app_desc_t d;
      s.valid = esp_ota_get_partition_description(s.part, &d) == ESP_OK;   // 先頭の 0xE9 と記述の確認
      if (s.valid) {
        // 名前と版は入れたとき（ランチャー）か最初の起動（アプリの begin）が NVS の sN に残した「id|版」
        char key[3] = {'s', (char)('0' + i), 0};
        String v = nvs.getString(key, "");
        int bar = v.indexOf('|');
        strlcpy(s.name, bar > 0 ? v.substring(0, bar).c_str() : "不明のアプリ", sizeof(s.name));
        strlcpy(s.version, bar > 0 ? v.substring(bar + 1).c_str() : "", sizeof(s.version));
      }
    }
    slots.push_back(s);
  }
  nvs.end();
}

// 共通の Wi-Fi 設定（NVS 名前空間 cdwifi）。コンパニオンの cdcomp から 1 回だけ取り込む移行も兼ねる。
bool loadWifi(String &ssid, String &pass) {
  Preferences p;
  if (p.begin("cdwifi", true)) {
    ssid = p.getString("ssid", "");
    pass = p.getString("pass", "");
    p.end();
  }
  if (ssid.length()) return true;
  if (p.begin("cdcomp", true)) {   // 0.4.x のコンパニオンの設定（読むだけ）
    ssid = p.getString("ssid", "");
    pass = p.getString("wpass", "");
    p.end();
  }
  return ssid.length() > 0;
}

// 「いま起動を試している」印。アプリが confirm() で ok に同じ番号を書けば正常。書かれなければ失敗の疑い。
bool lastBootFailed() {
  Preferences p;
  if (!p.begin("cdlaunch", true)) return false;
  uint32_t t = p.getUInt("try", 0), ok = p.getUInt("ok", 0);
  p.end();
  return t != 0 && ok != t;
}

[[noreturn]] void boot(const Slot &s) {
  Preferences p;
  if (p.begin("cdlaunch", false)) {
    p.putUInt("try", p.getUInt("try", 0) + 1);
    p.end();
  }
  esp_ota_set_boot_partition(s.part);
  esp_restart();
  for (;;) {}
}

void draw() {
  cv.fillScreen(TFT_BLACK);
  cv.setTextDatum(middle_center);
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  cv.setTextColor(TFT_CYAN);
  cv.drawString("ControlDeck ランチャー", CX, 52);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  if (screen == Screen::Home) {
    for (size_t i = 0; i < slots.size(); i++) {
      int y = 110 + (int)i * 62;
      bool sel = (int)i == cursor;
      cv.fillRoundRect(60, y, W - 120, 52, 10, sel ? 0x2124 : 0x0841);
      cv.setTextColor(slots[i].bootable() ? TFT_WHITE : 0x7BEF);
      String line = slots[i].bootable() ? String(slots[i].name) + " " + slots[i].version : String("（空き）");
      cv.drawString(line, CX, y + 26);
    }
    cv.setTextColor(0xBDF7);
    cv.drawString(lastBootFailed() ? "前の起動は確認できませんでした" : "タッチで起動 / B で診断", CX, 390);
  } else if (screen == Screen::Diag) {
    cv.setTextColor(TFT_WHITE);
    String l[5] = {String("ランチャー ") + LAUNCHER_VERSION, String("heap ") + ESP.getFreeHeap(), String("psram ") + ESP.getFreePsram(),
                   String("電池 ") + M5.Power.getBatteryLevel() + "%", String("リセット理由 ") + (int)esp_reset_reason()};
    for (int i = 0; i < 5; i++) cv.drawString(l[i], CX, 120 + i * 44);
  }
  cv.pushSprite(0, 0);
}
}  // namespace

void setup() {
  auto c = M5.config();
  c.output_power = false;
  M5.begin(c);
  M5.Display.setBrightness(120);
  cv.setColorDepth(16);
  cv.setPsram(true);
  cv.createSprite(M5.Display.width(), M5.Display.height());
  scanSlots();
  draw();
}

void loop() {
  M5.update();
  auto t = M5.Touch.getDetail();
  if (screen == Screen::Home) {
    if (M5.BtnA.wasClicked()) {
      cursor = (cursor + 1) % (int)slots.size();
      draw();
    } else if (M5.BtnA.wasHold() && slots[cursor].bootable()) {
      boot(slots[cursor]);
    } else if (t.wasClicked()) {
      int i = (t.y - 110) / 62;
      if (i >= 0 && i < (int)slots.size() && slots[i].bootable()) boot(slots[i]);
    } else if (M5.BtnB.wasClicked()) {
      screen = Screen::Diag;
      draw();
    }
  } else if (M5.BtnB.wasClicked() || t.wasClicked()) {
    screen = Screen::Home;
    draw();
  }
  delay(10);
}
