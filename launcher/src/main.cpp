// ControlDeck StopWatch ランチャー（最小の BIOS）。設計: docs/launcher-design.md
// 役目: 待ち受け（時刻・日付・電池）／アプリの一覧（入っている・更新あり・未導入）／入れる・更新する／起動（自動・選んで・前の版で）／
//       Wi-Fi・組み付け（ポータル）／診断（画面・ControlDeck・USB シリアル）。
#include <M5Unified.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_sntp.h>
#include <esp_system.h>
#include <sys/time.h>
#include <vector>
#include "ctl.h"
#include "installer.h"
#include "portal.h"
#include "store.h"
#include "../shim/launcher_shim.h"

namespace {
constexpr int W = 466, CX = 233;
constexpr uint16_t C_BG = 0x0000, C_FG = 0xFFFF, C_DIM = 0x7BEF, C_ACCENT = 0x07FF, C_WARN = 0xFD20, C_ERR = 0xF800, C_OK = 0x07E0;
constexpr uint16_t C_CARD = 0x0841, C_SEL = 0x2124, C_BTN = 0x2945;
constexpr int NSLOT = 3;   // ota_0〜2（各 4MB）。2 つのアプリ＋更新用の空き 1 面
constexpr uint32_t AUTO_SPLASH_MS = 1500;   // 起動の最初にランチャーに留まれる時間

// ------------------------------------------------------------ 状態
struct Slot {
  const esp_partition_t *part = nullptr;
  bool valid = false;   // 先頭が 0xE9 で、アプリの記述（esp_app_desc_t）が読める
  String id, ver;       // 台帳（cdlaunch の sN）の名乗り。無ければ id は "slotN"・名前は「不明のアプリ」
  bool known = false;   // 台帳に名乗りがある
};
Slot slots[NSLOT];
Cfg cfg;
std::vector<ctl::App> catalog;
bool catalogLoaded = false;
String notice, noticeErr;    // 画面の下に出す 1 行（noticeErr が空でなければ赤）
String lastInstallMsg = "-"; // 診断の ota 欄
struct Err { uint32_t t; String m; } errRing[20];
int errCount = 0;

M5Canvas cv(&M5.Display);
enum class Screen { Clock, Apps, Detail, Menu, Diag, Portal, Result, Splash } screen = Screen::Clock;
enum Bid { B_NONE, B_BOOT, B_INSTALL, B_PREV, B_DEL, B_BACK, B_MAIN_APPS, M_WIFI, M_REFRESH, M_TIME, M_AUTO, M_DIAG, M_SENDDIAG, R_BOOT, R_LATER, B_ROW0 = 100 };
struct Btn { int x, y, w, h; String label; int id; uint16_t col; bool enabled; };
std::vector<Btn> btns;
int page = 0;
String detailId;
bool confirmDel = false;
int pendingBoot = -1;   // 入れた直後に「この版で起動」できる面
String resultTitle, resultLine;
bool resultOk = true;
bool failedBoot = false;      // 前の起動が確認できなかった・異常終了した
String failedReason;
uint32_t lastAct = 0;
bool awake = true, dimmed = false;
int lastMinute = -1;

const char *resetName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "poweron";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "int_wdt";
    case ESP_RST_TASK_WDT: return "task_wdt";
    case ESP_RST_WDT: return "wdt";
    case ESP_RST_DEEPSLEEP: return "deepsleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_EXT: return "ext";
    default: return "other";
  }
}

void logErr(const String &m) {
  errRing[errCount % 20] = {millis() / 1000, m};
  errCount++;
}

// ------------------------------------------------------------ 面と台帳
void scanSlots() {
  for (int i = 0; i < NSLOT; i++) {
    Slot &s = slots[i];
    s = Slot();
    s.part = esp_partition_find_first(ESP_PARTITION_TYPE_APP, (esp_partition_subtype_t)(ESP_PARTITION_SUBTYPE_APP_OTA_MIN + i), nullptr);
    if (!s.part) continue;
    esp_app_desc_t d;
    s.valid = esp_ota_get_partition_description(s.part, &d) == ESP_OK;   // 先頭の 0xE9 と記述の確認
    if (!s.valid) continue;
    String v = ledger::get(ledger::slotKey(i).c_str());
    int bar = v.indexOf('|');
    if (bar > 0) {
      s.id = v.substring(0, bar);
      s.ver = v.substring(bar + 1);
      s.known = true;
    } else {
      s.id = String("slot") + i;   // USB で直に書かれたもの。最初の起動で begin() が名乗る
    }
  }
}

int actSlot(const String &id) {   // そのアプリが選んだとき起動する面（台帳の A_<id>。無効なら一番新しい版）
  Preferences p;
  int want = -1;
  if (p.begin("cdlaunch", true)) { want = p.getInt(ledger::actKey(id).c_str(), -1); p.end(); }
  if (want >= 0 && want < NSLOT && slots[want].valid && slots[want].id == id) return want;
  int best = -1;
  for (int i = 0; i < NSLOT; i++)
    if (slots[i].valid && slots[i].id == id && (best < 0 || ctl::cmpVer(slots[i].ver, slots[best].ver) > 0)) best = i;
  return best;
}
void setAct(const String &id, int slot) {
  Preferences p;
  if (p.begin("cdlaunch", false)) { p.putInt(ledger::actKey(id).c_str(), slot); p.end(); }
}

struct Row {
  String id, name;
  int act = -1, other = -1;   // 起動する面・別の版の面
  String ver;                 // 入っている版（起動する面）
  const ctl::App *cat = nullptr;
  bool update = false, blocked = false;
};
std::vector<Row> rows;

const ctl::App *findCat(const String &id) {
  for (auto &a : catalog)
    if (a.id == id) return &a;
  return nullptr;
}

void buildRows() {
  rows.clear();
  auto add = [&](const String &id, const String &fallbackName) {
    for (auto &r : rows)
      if (r.id == id) return;
    Row r;
    r.id = id;
    r.cat = findCat(id);
    r.name = r.cat ? r.cat->name : fallbackName;
    r.act = actSlot(id);
    for (int i = 0; i < NSLOT; i++)
      if (i != r.act && slots[i].valid && slots[i].id == id) r.other = i;
    if (r.act >= 0) r.ver = slots[r.act].ver;
    if (r.cat) {
      String newest = r.ver;
      for (int i = 0; i < NSLOT; i++)
        if (slots[i].valid && slots[i].id == id && ctl::cmpVer(slots[i].ver, newest) > 0) newest = slots[i].ver;
      r.update = r.act < 0 || newest.isEmpty() || ctl::cmpVer(r.cat->version, newest) > 0;
      r.blocked = r.cat->minLauncher.length() && ctl::cmpVer(r.cat->minLauncher, LAUNCHER_VERSION) > 0;
    }
    rows.push_back(r);
  };
  for (int i = 0; i < NSLOT; i++)
    if (slots[i].valid) add(slots[i].id, slots[i].known ? slots[i].id : String("不明のアプリ（面 ") + i + "）");
  for (auto &a : catalog) add(a.id, a.name);
}
Row *findRow(const String &id) {
  for (auto &r : rows)
    if (r.id == id) return &r;
  return nullptr;
}

// 入れる先の面（3 面＝2 つのアプリ＋更新用の空き 1 面）。起動する面（act）は壊さない。空き面 → 同じアプリの控えの面 → 別のアプリの控えの面（前の版）
int chooseTarget(const String &id) {
  int act = actSlot(id);
  for (int i = 0; i < NSLOT; i++)
    if (i != act && slots[i].part && !slots[i].valid) return i;
  for (int i = 0; i < NSLOT; i++)
    if (i != act && slots[i].part && slots[i].id == id) return i;
  for (int i = 0; i < NSLOT; i++) {
    if (!slots[i].part || slots[i].id == id) continue;
    int a2 = actSlot(slots[i].id);
    if (i != a2) return i;
  }
  return -1;
}

[[noreturn]] void bootSlot(int i) {
  if (slots[i].valid) setAct(slots[i].id, i);
  ledger::noteBoot(i);
  esp_ota_set_boot_partition(slots[i].part);
  esp_restart();
  for (;;) {}
}

// ------------------------------------------------------------ 時刻
bool clockKnown() { return time(nullptr) > 1735689600; }   // 2025-01-01 以降

void restoreClockFromRtc() {
  setenv("TZ", "UTC0", 1);
  tzset();
  if (!M5.Rtc.isEnabled()) return;
  m5::rtc_datetime_t dt;
  if (!M5.Rtc.getDateTime(&dt) || dt.date.year < 2024) return;
  struct tm tmv = {};
  tmv.tm_year = dt.date.year - 1900;
  tmv.tm_mon = dt.date.month - 1;
  tmv.tm_mday = dt.date.date;
  tmv.tm_hour = dt.time.hours;
  tmv.tm_min = dt.time.minutes;
  tmv.tm_sec = dt.time.seconds;
  struct timeval tv = {mktime(&tmv), 0};
  settimeofday(&tv, nullptr);
}

void setClock(time_t epoch) {
  struct timeval tv = {epoch, 0};
  settimeofday(&tv, nullptr);
  if (M5.Rtc.isEnabled()) {
    struct tm tmv;
    gmtime_r(&epoch, &tmv);
    M5.Rtc.setDateTime(&tmv);   // RTC は UTC で持つ
  }
  ledger::putU("sn", (uint32_t)epoch);
}

void localTm(struct tm &out) {
  time_t t = time(nullptr) + (time_t)cfg.tzMin * 60;
  gmtime_r(&t, &out);
}

// Wi-Fi が入っている間に呼ぶ。SNTP で合わせる（失敗したら ControlDeck の now）。時差は ControlDeck の status から
bool syncTime(String &how) {
  if (WiFi.status() != WL_CONNECTED) return false;
  bool done = false;
  sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
  configTime(0, 0, "ntp.nict.jp", "pool.ntp.org");
  for (int i = 0; i < 60 && !done; i++) {
    delay(100);
    done = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED;
  }
  if (done) {
    setClock(time(nullptr));
    how = "SNTP";
  }
  uint32_t now = 0;
  int tz = cfg.tzMin;
  String err;
  if (cfg.url.length() && cfg.key.length() && ctl::fetchTime(cfg, now, tz, err)) {
    if (tz != cfg.tzMin) {
      cfg.tzMin = tz;
      store::saveTz(tz);
    }
    if (!done && now > 1735689600) {
      setClock(now);
      done = true;
      how = "ControlDeck";
    }
  }
  return done;
}

// ------------------------------------------------------------ 画面の部品
void drawTitle(const String &t, uint16_t col = C_ACCENT) {
  cv.setTextDatum(middle_center);
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  cv.setTextColor(col);
  cv.drawString(t, CX, 50);
}
void addBtn(int x, int y, int w, int h, const String &label, int id, uint16_t col = C_BTN, bool en = true) {
  btns.push_back({x, y, w, h, label, id, col, en});
  cv.fillRoundRect(x, y, w, h, 10, en ? col : C_CARD);
  cv.setTextColor(en ? C_FG : C_DIM);
  cv.setTextDatum(middle_center);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.drawString(label, x + w / 2, y + h / 2);
}
void drawNotice(int y) {
  if (notice.isEmpty() && noticeErr.isEmpty()) return;
  cv.setFont(&fonts::lgfxJapanGothicP_20);
  cv.setTextDatum(middle_center);
  cv.setTextColor(noticeErr.length() ? C_ERR : C_WARN);
  cv.drawString(noticeErr.length() ? noticeErr : notice, CX, y);
}
void setNotice(const String &m, bool err = false) {
  notice = err ? "" : m;
  noticeErr = err ? m : "";
}
int batteryPct() { return M5.Power.getBatteryLevel(); }
bool charging() { return M5.Power.isCharging(); }

// 長い処理の途中経過（描画だけ。タッチは受けない）
void showProgress(const String &title, const String &line, float frac = -1) {
  cv.fillScreen(C_BG);
  drawTitle(title);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextDatum(middle_center);
  cv.setTextColor(C_FG);
  cv.drawString(line, CX, 200);
  if (frac >= 0) {
    cv.drawRoundRect(83, 250, 300, 24, 8, C_DIM);
    cv.fillRoundRect(85, 252, (int)(296 * constrain(frac, 0.f, 1.f)), 20, 6, C_ACCENT);
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.drawString(String((int)(frac * 100)) + "%", CX, 300);
  }
  cv.pushSprite(0, 0);
}
void progressCb(float f) {
  static int lastPct = -1;
  int pct = (int)(f * 100);
  if (pct == lastPct || (pct % 2)) return;   // 2% ごとに描く
  lastPct = pct;
  showProgress("入れています", "電源を切らないでください", f);
}

// ------------------------------------------------------------ 画面
void drawClock() {
  cv.fillScreen(C_BG);
  struct tm t;
  localTm(t);
  bool known = clockKnown();
  cv.setTextDatum(middle_center);
  cv.setTextColor(known ? C_FG : C_DIM);
  cv.setFont(&fonts::Font7);
  cv.setTextSize(2);
  char b[16];
  if (known) snprintf(b, sizeof(b), "%02d:%02d", t.tm_hour, t.tm_min);
  else snprintf(b, sizeof(b), "--:--");
  cv.drawString(b, CX, 190);
  cv.setTextSize(1);
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  static const char *wd[] = {"日", "月", "火", "水", "木", "金", "土"};
  if (known) {
    char d[32];
    snprintf(d, sizeof(d), "%d月%d日（%s）", t.tm_mon + 1, t.tm_mday, wd[t.tm_wday % 7]);
    cv.setTextColor(C_ACCENT);
    cv.drawString(d, CX, 290);
  } else {
    cv.setTextColor(C_WARN);
    cv.drawString("時刻を合わせてください", CX, 290);
  }
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  char bat[40];
  snprintf(bat, sizeof(bat), "電池 %d%%%s", batteryPct(), charging() ? " 充電中" : "");
  cv.setTextColor(batteryPct() < 20 && !charging() ? C_ERR : C_FG);
  cv.drawString(bat, CX, 340);
  if (failedBoot) {
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(C_WARN);
    cv.drawString(failedReason, CX, 385);
  } else {
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(C_DIM);
    cv.drawString("タッチでアプリの一覧", CX, 395);
  }
  cv.pushSprite(0, 0);
}

String stateText(const Row &r, uint16_t &col) {
  if (r.blocked) { col = C_ERR; return "ランチャーの更新が必要（USB）"; }
  if (r.act < 0) { col = C_DIM; return "未導入  ->  " + (r.cat ? r.cat->version : String("-")); }
  if (r.update) { col = C_WARN; return "v" + r.ver + "  更新あり " + r.cat->version; }
  col = C_OK;
  return "v" + r.ver + "  入っている";
}

void drawApps() {
  cv.fillScreen(C_BG);
  btns.clear();
  buildRows();
  drawTitle("アプリ");
  int perPage = 4, pages = max(1, ((int)rows.size() + perPage - 1) / perPage);
  page = constrain(page, 0, pages - 1);
  for (int k = 0; k < perPage; k++) {
    int i = page * perPage + k;
    if (i >= (int)rows.size()) break;
    int y = 86 + k * 68;
    const Row &r = rows[i];
    cv.fillRoundRect(52, y, W - 104, 62, 10, C_CARD);
    btns.push_back({52, y, W - 104, 62, "", B_ROW0 + i, C_CARD, true});
    uint16_t col;
    String st = stateText(r, col);
    cv.setTextDatum(middle_left);
    cv.setFont(&fonts::lgfxJapanGothicP_24);
    cv.setTextColor(C_FG);
    bool failedHere = failedBoot && ledger::lastSlot() >= 0 && ledger::lastSlot() < NSLOT && slots[ledger::lastSlot()].id == r.id;
    cv.drawString((failedHere ? "! " : "") + r.name, 68, y + 19);
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(col);
    cv.drawString(st, 68, y + 44);
  }
  if (rows.empty()) {
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextDatum(middle_center);
    cv.setTextColor(C_DIM);
    cv.drawString(cfg.ready() ? "アプリがありません。目録を更新" : "先に Wi-Fi と組み付けを設定", CX, 190);
  }
  if (pages > 1) {
    cv.setFont(&fonts::lgfxJapanGothicP_16);
    cv.setTextDatum(middle_center);
    cv.setTextColor(C_DIM);
    cv.drawString(String(page + 1) + "/" + pages + "  A でページ送り", CX, 362);
  }
  drawNotice(346);
  addBtn(108, 376, 120, 44, "戻る", B_BACK);
  addBtn(238, 376, 120, 44, "メニュー", B_MAIN_APPS);
  cv.pushSprite(0, 0);
}

void drawDetail() {
  cv.fillScreen(C_BG);
  btns.clear();
  buildRows();
  Row *r = findRow(detailId);
  if (!r) { screen = Screen::Apps; drawApps(); return; }
  drawTitle(r->name);
  cv.setFont(&fonts::lgfxJapanGothicP_20);
  cv.setTextDatum(middle_center);
  uint16_t col;
  cv.setTextColor(C_DIM);
  String l1 = r->act >= 0 ? String("入っている v") + r->ver + "（面 " + r->act + "）" : String("入っていません");
  cv.drawString(l1, CX, 88);
  cv.setTextColor(r->update ? C_WARN : C_DIM);
  String l2 = r->cat ? String("目録 v") + r->cat->version + "  " + String(r->cat->size / 1024) + "KB" : String("目録にありません");
  if (r->other >= 0) l2 += String("  別の版 v") + slots[r->other].ver;
  cv.drawString(l2, CX, 114);
  (void)col;
  bool canInstall = r->cat && r->update && !r->blocked && cfg.ready();
  int y = 140;
  addBtn(93, y, 280, 46, "起動", B_BOOT, 0x0320, r->act >= 0);
  y += 54;
  addBtn(93, y, 280, 46, r->act >= 0 ? "更新する" : "入れる", B_INSTALL, C_BTN, canInstall);
  y += 54;
  String prevLabel = r->other >= 0 ? String("前の版で起動 v") + slots[r->other].ver : String("前の版で起動");
  addBtn(93, y, 280, 46, prevLabel, B_PREV, failedBoot ? 0x8200 : C_BTN, r->other >= 0);
  y += 54;
  addBtn(93, y, 280, 46, confirmDel ? "もう一度で削除" : "削除", B_DEL, confirmDel ? C_ERR : C_BTN, r->act >= 0 || r->other >= 0);
  y += 54;
  addBtn(143, y, 180, 40, "戻る", B_BACK);
  drawNotice(y + 52 > 440 ? 436 : y + 52);
  cv.pushSprite(0, 0);
}

void drawMenu() {
  cv.fillScreen(C_BG);
  btns.clear();
  drawTitle("メニュー");
  addBtn(83, 84, 300, 46, "Wi-Fi・組み付け", M_WIFI);
  addBtn(83, 138, 300, 46, "目録を更新", M_REFRESH, C_BTN, cfg.ready());
  addBtn(83, 192, 300, 46, "時刻を合わせる", M_TIME, C_BTN, cfg.wifiSet());
  addBtn(83, 246, 300, 46, cfg.autoStart ? "自動起動: 入" : "自動起動: 切", M_AUTO);
  addBtn(83, 300, 300, 46, "診断", M_DIAG);
  addBtn(143, 360, 180, 44, "戻る", B_BACK);
  drawNotice(424);
  cv.pushSprite(0, 0);
}

void drawDiag() {
  cv.fillScreen(C_BG);
  btns.clear();
  drawTitle("診断");
  cv.setFont(&fonts::lgfxJapanGothicP_20);
  cv.setTextDatum(middle_center);
  cv.setTextColor(C_FG);
  uint32_t t = ledger::getU("try"), ok = ledger::getU("ok");
  String l[8] = {String("ランチャー ") + LAUNCHER_VERSION + "  " + resetName(esp_reset_reason()),
                 String("heap ") + ESP.getFreeHeap() + "  psram " + ESP.getFreePsram(),
                 String("電池 ") + batteryPct() + "%" + (charging() ? " 充電中" : "") + "  " + M5.Power.getBatteryVoltage() + "mV",
                 String("起動 試行 ") + t + " / 確認 " + ok + (t != ok ? "  !" : ""),
                 String("Wi-Fi ") + (cfg.wifiSet() ? cfg.ssid : String("未設定")),
                 String("ControlDeck ") + (cfg.key.length() ? "組み付け済み" : "未組み付け"),
                 "", ""};
  for (int i = 0; i < 6; i++) cv.drawString(l[i], CX, 90 + i * 30);
  for (int i = 0; i < NSLOT; i++) {
    cv.setTextColor(slots[i].valid ? C_FG : C_DIM);
    String s = String("面") + i + " " + (slots[i].valid ? (slots[i].id + " " + slots[i].ver) : String("空き"));
    cv.setFont(&fonts::lgfxJapanGothicP_16);
    cv.drawString(s, CX, 276 + i * 20);
  }
  drawNotice(362);
  addBtn(83, 376, 150, 44, "送る", M_SENDDIAG, C_BTN, cfg.ready());
  addBtn(243, 376, 140, 44, "戻る", B_BACK);
  cv.pushSprite(0, 0);
}

void drawPortal() {
  cv.fillScreen(C_BG);
  btns.clear();
  drawTitle("Wi-Fi・組み付け");
  cv.setFont(&fonts::lgfxJapanGothicP_20);
  cv.setTextDatum(middle_center);
  cv.setTextColor(C_FG);
  cv.drawString("スマホの Wi-Fi で次へつなぐ", CX, 100);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextColor(C_ACCENT);
  cv.drawString(portal::apName(), CX, 150);
  cv.setTextColor(C_FG);
  cv.drawString("パスワード " + portal::apPassword(), CX, 190);
  cv.setFont(&fonts::lgfxJapanGothicP_20);
  cv.setTextColor(C_DIM);
  cv.drawString("開く設定ページに情報を入れる", CX, 236);
  cv.drawString("(開かなければ http://192.168.4.1)", CX, 262);
  cv.setTextColor(C_WARN);
  cv.drawString(portal::lastMessage(), CX, 310);
  addBtn(143, 360, 180, 44, "やめる", B_BACK);
  cv.pushSprite(0, 0);
}

void drawResult() {
  cv.fillScreen(C_BG);
  btns.clear();
  drawTitle(resultTitle, resultOk ? C_OK : C_ERR);
  cv.setFont(&fonts::lgfxJapanGothicP_20);
  cv.setTextDatum(middle_center);
  cv.setTextColor(C_FG);
  cv.drawString(resultLine, CX, 160);
  if (resultOk && pendingBoot >= 0) {
    cv.setTextColor(C_DIM);
    cv.drawString("古い版は次の更新まで「前の版」で残ります", CX, 200);
    addBtn(93, 250, 280, 52, "今すぐ起動", R_BOOT, 0x0320);
    addBtn(93, 314, 280, 52, "あとで", R_LATER);
  } else {
    addBtn(143, 300, 180, 52, "戻る", R_LATER);
  }
  cv.pushSprite(0, 0);
}

void draw() {
  switch (screen) {
    case Screen::Clock: drawClock(); break;
    case Screen::Apps: drawApps(); break;
    case Screen::Detail: drawDetail(); break;
    case Screen::Menu: drawMenu(); break;
    case Screen::Diag: drawDiag(); break;
    case Screen::Portal: drawPortal(); break;
    case Screen::Result: drawResult(); break;
    default: break;
  }
}
void go(Screen s) {
  screen = s;
  if (s != Screen::Detail) confirmDel = false;
  draw();
}

// ------------------------------------------------------------ 診断（ControlDeck へ・USB シリアルへ）
String buildDiag() {
  JsonDocument d;
  d["kind"] = "launcher";
  d["fw"] = LAUNCHER_VERSION;
  d["uptime_s"] = millis() / 1000;
  d["reset"] = resetName(esp_reset_reason());
  JsonObject b = d["battery"].to<JsonObject>();
  b["mv"] = M5.Power.getBatteryVoltage();
  b["pct"] = batteryPct();
  b["charging"] = charging();
  JsonObject w = d["wifi"].to<JsonObject>();
  w["rssi"] = WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
  JsonObject m = d["mem"].to<JsonObject>();
  m["heap"] = ESP.getFreeHeap();
  m["heap_min"] = ESP.getMinFreeHeap();
  m["psram"] = ESP.getFreePsram();
  // 台帳。ControlDeck は入れ子 1 段・文字列の配列しか残さないので、面は "id|版" の文字列で並べる
  JsonObject lg = d["ledger"].to<JsonObject>();
  lg["try"] = ledger::getU("try");
  lg["ok"] = ledger::getU("ok");
  lg["last"] = ledger::lastSlot();
  lg["auto"] = cfg.autoStart;
  JsonArray sl = d["slots"].to<JsonArray>();
  String summary;
  for (int i = 0; i < NSLOT; i++) {
    String s = slots[i].valid ? slots[i].id + "|" + slots[i].ver : String("");
    sl.add(s);
    if (s.length()) summary += (summary.length() ? ", " : "") + String("ota_") + i + ":" + slots[i].id + " " + slots[i].ver;
  }
  d["ota"] = String("launcher ") + LAUNCHER_VERSION + " / " + (summary.length() ? summary : String("アプリなし")) + " / " + lastInstallMsg;
  JsonArray errs = d["errors"].to<JsonArray>();
  int n = min(errCount, 20);
  for (int i = max(0, errCount - n); i < errCount; i++) {
    JsonObject e = errs.add<JsonObject>();
    e["t"] = errRing[i % 20].t;
    e["m"] = errRing[i % 20].m;
  }
  String out;
  serializeJson(d, out);
  return out;
}

bool sendDiag() {   // Wi-Fi が入っているときに呼ぶ
  if (!cfg.ready() || WiFi.status() != WL_CONNECTED) return false;
  return ctl::postDiag(cfg, buildDiag());
}

// ------------------------------------------------------------ 操作
bool connectWifi() {
  if (!cfg.wifiSet()) { setNotice("Wi-Fi が未設定です", true); return false; }
  showProgress("つないでいます", cfg.ssid);
  if (!ctl::wifiConnect(cfg, 20000)) {
    ctl::wifiOff();
    setNotice("Wi-Fi につながりません", true);
    logErr("wifi connect failed");
    return false;
  }
  return true;
}

bool refreshCatalog() {
  if (!cfg.ready()) { setNotice("先に Wi-Fi と組み付けを設定してください", true); return false; }
  if (!connectWifi()) return false;
  showProgress("目録を取っています", cfg.url);
  String err;
  int n = ctl::fetchApps(cfg, catalog, err);
  if (n < 0) {
    setNotice("目録を取れません: " + err, true);
    logErr("catalog: " + err);
    sendDiag();
    ctl::wifiOff();
    return false;
  }
  catalogLoaded = true;
  String how;
  uint32_t sn = ledger::getU("sn");
  if (!clockKnown() || (clockKnown() && time(nullptr) - (time_t)sn > 86400)) syncTime(how);   // 時刻は 1 日 1 回まで
  sendDiag();   // 状態の更新のついで（同じ接続）
  ctl::wifiOff();
  setNotice(String(n) + " 件のアプリがあります");
  return true;
}

String batteryRefusal() {
  if (charging() || batteryPct() >= 50) return "";
  return String("電池が ") + batteryPct() + "% です。充電するか 50% 以上にしてください";
}

void installApp(const String &id) {
  const ctl::App *a = findCat(id);
  if (!a) { setNotice("目録にありません", true); return; }
  ctl::App app = *a;   // 取り直しで目録が入れ替わっても使えるよう写す
  if (app.minLauncher.length() && ctl::cmpVer(app.minLauncher, LAUNCHER_VERSION) > 0) {
    setNotice("ランチャーの更新（USB）が先に必要です", true);
    return;
  }
  String why = batteryRefusal();
  if (why.length()) { setNotice(why, true); return; }
  int target = chooseTarget(id);
  if (target < 0) { setNotice("空き面がありません。別のアプリを削除してください", true); return; }
  if (app.size > slots[target].part->size) { setNotice("面より大きいアプリです", true); return; }
  if (!connectWifi()) return;
  ledger::put(ledger::slotKey(target).c_str(), "");   // 書き始めたら、前の名乗りは無効
  showProgress("入れています", "電源を切らないでください", 0);
  String err = installer::install(ctl::binUrl(cfg, app), cfg.key, slots[target].part, app.size, app.sha256, progressCb);
  if (err.isEmpty()) {
    ledger::put(ledger::slotKey(target).c_str(), id + "|" + app.version);
    setAct(id, target);   // 台帳を新しい面へ切り替える。古い面は「前の版」として残り、次の更新で空きになる
    lastInstallMsg = "installed " + id + " " + app.version + " -> ota_" + target;
    pendingBoot = target;
    resultOk = true;
    resultTitle = "入れました";
    resultLine = app.name + " v" + app.version + "（面 " + target + "）";
  } else {
    lastInstallMsg = "install failed " + id + ": " + err;
    logErr(lastInstallMsg);
    pendingBoot = -1;
    resultOk = false;
    resultTitle = "入りませんでした";
    resultLine = err;
  }
  sendDiag();
  ctl::wifiOff();
  scanSlots();
  go(Screen::Result);
}

void removeApp(const String &id) {
  for (int i = 0; i < NSLOT; i++)
    if (slots[i].valid && slots[i].id == id) {
      installer::invalidate(slots[i].part);
      ledger::put(ledger::slotKey(i).c_str(), "");
    }
  Preferences p;
  if (p.begin("cdlaunch", false)) { p.remove(ledger::actKey(id).c_str()); p.end(); }
  scanSlots();
  setNotice("削除しました");
}

void runPortal() {
  portal::begin(cfg);
  go(Screen::Portal);
  uint32_t lastDraw = 0;
  while (screen == Screen::Portal) {
    M5.update();
    portal::loop();
    auto t = M5.Touch.getDetail();
    if (M5.BtnB.wasClicked() || (t.wasReleased() && t.y >= 340)) break;
    if (portal::finished()) { setNotice("保存しました"); break; }
    if (millis() - lastDraw > 800) { lastDraw = millis(); drawPortal(); }
    delay(5);
  }
  portal::end();
  store::load(cfg);
  go(Screen::Menu);
}

// ------------------------------------------------------------ USB のシリアル（最小のコマンド）
void serialHelp() {
  Serial.println("ControlDeck launcher " LAUNCHER_VERSION);
  Serial.println("commands: ver | slots | ledger | wifi | diag | erase <0-2> | help");
}
void serialCommand(String line) {
  line.trim();
  if (line.isEmpty()) return;
  if (line == "ver") {
    Serial.printf("launcher %s reset=%s heap=%u psram=%u\n", LAUNCHER_VERSION, resetName(esp_reset_reason()), ESP.getFreeHeap(), ESP.getFreePsram());
  } else if (line == "slots") {
    for (int i = 0; i < NSLOT; i++)
      Serial.printf("ota_%d valid=%d id=%s ver=%s size=%u\n", i, slots[i].valid, slots[i].id.c_str(), slots[i].ver.c_str(), slots[i].part ? slots[i].part->size : 0);
  } else if (line == "ledger") {
    Serial.printf("try=%u ok=%u last=%d auto=%d failed=%d\n", ledger::getU("try"), ledger::getU("ok"), ledger::lastSlot(), cfg.autoStart, failedBoot);
    for (int i = 0; i < NSLOT; i++) Serial.printf("s%d=%s\n", i, ledger::get(ledger::slotKey(i).c_str()).c_str());
  } else if (line == "wifi") {   // パスワードと鍵は出さない
    Serial.printf("ssid=%s url=%s key=%s name=%s tz=%d\n", cfg.ssid.c_str(), cfg.url.c_str(), cfg.key.length() ? "set" : "none", cfg.name.c_str(), cfg.tzMin);
  } else if (line == "diag") {
    Serial.println(buildDiag());
  } else if (line.startsWith("erase ")) {
    int i = line.substring(6).toInt();
    if (i < 0 || i >= NSLOT || !slots[i].part) { Serial.println("bad slot"); return; }
    installer::invalidate(slots[i].part);
    ledger::put(ledger::slotKey(i).c_str(), "");
    scanSlots();
    Serial.printf("erased ota_%d\n", i);
  } else {
    serialHelp();
  }
}
void serialPoll() {
  static String buf;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') { serialCommand(buf); buf = ""; }
    else if (buf.length() < 64) buf += c;
  }
}

// ------------------------------------------------------------ 起動
// 自動起動してよいか。最後に起動した面が有効で、前回確認できていて、異常終了で戻ったのではなく、アプリが自分で戻ったのでもないとき
bool wantAuto(int &slot, bool stayFlag) {
  esp_reset_reason_t r = esp_reset_reason();
  if (ledger::lastBootFailed()) {
    failedBoot = true;
    failedReason = "前の起動は確認できませんでした";
  } else if (r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT || r == ESP_RST_BROWNOUT) {
    failedBoot = true;
    failedReason = String("異常終了で戻りました（") + resetName(r) + "）";
  }
  if (failedBoot || stayFlag || !cfg.autoStart) return false;
  int ls = ledger::lastSlot();
  if (ls < 0 || ls >= NSLOT || !slots[ls].valid) return false;
  slot = ls;
  return true;
}

// 1.5 秒の画面。タッチ・A・B のどれかでランチャーに留まる。true なら留まる
bool splashStay(int slot) {
  String name = slots[slot].known ? slots[slot].id : String("アプリ");
  if (const ctl::App *a = findCat(slots[slot].id)) name = a->name;
  uint32_t t0 = millis();
  M5.update();
  while (millis() - t0 < AUTO_SPLASH_MS) {
    M5.update();
    if (M5.BtnA.wasPressed() || M5.BtnB.wasPressed() || M5.Touch.getDetail().wasPressed()) return true;
    float f = (float)(millis() - t0) / AUTO_SPLASH_MS;
    cv.fillScreen(C_BG);
    cv.setTextDatum(middle_center);
    cv.setFont(&fonts::lgfxJapanGothicP_28);
    cv.setTextColor(C_FG);
    cv.drawString(name, CX, 160);
    cv.setFont(&fonts::lgfxJapanGothicP_24);
    cv.setTextColor(C_ACCENT);
    cv.drawString("を起動します", CX, 204);
    cv.drawRoundRect(103, 250, 260, 14, 6, C_DIM);
    cv.fillRoundRect(105, 252, (int)(256 * f), 10, 4, C_ACCENT);
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(C_DIM);
    cv.drawString("タッチ・A・B でランチャーに留まる", CX, 310);
    cv.pushSprite(0, 0);
    delay(20);
  }
  return false;
}

void setBright(uint8_t v) { M5.Display.setBrightness(v); }

void handleTap(int x, int y) {
  // 当たりはボタンの外側へ kTapSlop px まで広げ、重なり・すき間では中心までの距離（矩形からの距離）が最も近いものにする。
  // 丸い 466px の面に指（約 8mm = 84px）で押すので、描いた四角ぴったりの判定では端や間が「効かない」（利用者 2026-12-06）
  constexpr int kTapSlop = 18;
  int hit = B_NONE;
  long best = 1L << 30;
  for (auto &b : btns) {
    if (!b.enabled) continue;
    int dx = x < b.x ? b.x - x : (x >= b.x + b.w ? x - (b.x + b.w - 1) : 0);
    int dy = y < b.y ? b.y - y : (y >= b.y + b.h ? y - (b.y + b.h - 1) : 0);
    if (dx > kTapSlop || dy > kTapSlop) continue;
    long d = (long)dx * dx + (long)dy * dy;
    if (d < best) { best = d; hit = b.id; }
  }
  if (hit == B_NONE) return;
  if (hit >= B_ROW0) {
    int i = hit - B_ROW0;
    if (i < (int)rows.size()) { detailId = rows[i].id; setNotice(""); go(Screen::Detail); }
    return;
  }
  Row *r = screen == Screen::Detail ? findRow(detailId) : nullptr;
  switch (hit) {
    case B_BACK:
      setNotice("");
      if (screen == Screen::Detail) go(Screen::Apps);
      else if (screen == Screen::Apps) go(Screen::Clock);
      else go(screen == Screen::Diag ? Screen::Menu : Screen::Apps);
      break;
    case B_MAIN_APPS: setNotice(""); go(Screen::Menu); break;
    case B_BOOT: if (r && r->act >= 0) bootSlot(r->act); break;
    case B_PREV: if (r && r->other >= 0) bootSlot(r->other); break;
    case B_INSTALL: if (r) { String id = r->id; installApp(id); if (screen == Screen::Detail) draw(); } break;
    case B_DEL:
      if (!r) break;
      if (!confirmDel) { confirmDel = true; draw(); }
      else { removeApp(r->id); confirmDel = false; go(Screen::Apps); }
      break;
    case M_WIFI: runPortal(); break;
    case M_REFRESH: refreshCatalog(); go(Screen::Apps); break;
    case M_TIME: {
      String how;
      bool ok = connectWifi() && syncTime(how);
      if (ok) setNotice("時刻を合わせました（" + how + "）");
      else if (noticeErr.isEmpty()) setNotice("時刻を合わせられません", true);
      ctl::wifiOff();
      draw();
      break;
    }
    case M_AUTO: cfg.autoStart = !cfg.autoStart; store::setAuto(cfg.autoStart); draw(); break;
    case M_DIAG: setNotice(""); go(Screen::Diag); break;
    case M_SENDDIAG: {
      bool ok = connectWifi() && sendDiag();
      if (ok) setNotice("ControlDeck へ送りました");
      else if (noticeErr.isEmpty()) setNotice("送れませんでした", true);
      ctl::wifiOff();
      draw();
      break;
    }
    case R_BOOT: if (pendingBoot >= 0) bootSlot(pendingBoot); break;
    case R_LATER: pendingBoot = -1; go(Screen::Apps); break;
  }
}
}  // namespace

void setup() {
  auto c = M5.config();
  c.output_power = false;
  M5.begin(c);
  M5.Power.M5pm1.setLedEnLevel(false);   // 電源の横の緑のライトを消す（コンパニオン・ChaosWatch と同じ。利用者 2026-12-05）
  setCpuFrequencyMhz(80);   // 待ち受けが主。Wi-Fi は 80MHz でも使える
  Serial.begin(115200);
  setBright(120);
  cv.setColorDepth(16);
  cv.setPsram(true);
  cv.createSprite(M5.Display.width(), M5.Display.height());
  store::load(cfg);
  scanSlots();
  restoreClockFromRtc();
  bool stayFlag = ledger::takeFlag("stay");
  bool reqFlag = ledger::takeFlag("req");
  int autoSlot = -1;
  if (wantAuto(autoSlot, stayFlag) && !splashStay(autoSlot)) bootSlot(autoSlot);
  lastAct = millis();
  if (reqFlag && cfg.ready()) {   // アプリから「更新を頼む」で戻った
    refreshCatalog();
    go(Screen::Apps);
    return;
  }
  // 留まるときの時刻合わせ（1 日 1 回まで。Wi-Fi は終わったらすぐ切る）
  uint32_t sn = ledger::getU("sn");
  if (cfg.wifiSet() && (!clockKnown() || time(nullptr) - (time_t)sn > 86400) && !failedBoot) {
    String how;
    if (connectWifi()) {
      syncTime(how);
      ctl::wifiOff();
    }
    notice = "";
    noticeErr = "";
  }
  go(Screen::Clock);
}

void loop() {
  M5.update();
  serialPoll();
  auto t = M5.Touch.getDetail();
  // タップは自前で判定する。M5Unified の wasClicked() は、押している間に数 px 動くと flick、少し長く押すと hold になり
  // タップにならない（ランチャーのタッチが「効かない」原因、2026-12-06）。押した場所で当て、離したときに確定する:
  // 押していた時間が kTapMaxMs 未満で、動きが kTapMove px 以内ならタップ。
  constexpr uint32_t kTapMaxMs = 1200;
  constexpr int kTapMove = 48;
  static bool tDown = false, tWake = false;
  static int tx0 = 0, ty0 = 0;
  static uint32_t tT0 = 0;
  bool tap = false;
  if (t.wasPressed()) { tDown = true; tx0 = t.x; ty0 = t.y; tT0 = millis(); tWake = !awake; }
  if (tDown && t.isPressed() && (abs(t.x - tx0) > kTapMove || abs(t.y - ty0) > kTapMove)) tDown = false;  // なぞり
  if (tDown && t.wasReleased()) {
    tDown = false;
    tap = millis() - tT0 < kTapMaxMs && !tWake;  // 消灯から起こした指は操作にしない
  }
  bool input = M5.BtnA.wasPressed() || M5.BtnB.wasPressed() || t.wasPressed();
  if (input) {
    lastAct = millis();
    if (!awake) {   // 消灯からの復帰は、その入力で操作しない（暗い画面で何を押したか見えないため）
      awake = true;
      dimmed = false;
      setBright(120);
      draw();
      delay(150);
      return;
    }
    if (dimmed) {   // 減光は明るくするだけで、その入力もそのまま操作に使う（暗いだけで画面は見えている）
      dimmed = false;
      setBright(120);
    }
  }
  if (awake) {
    uint32_t idle = millis() - lastAct;
    if (idle > 45000) { awake = false; setBright(0); }
    else if (idle > 12000 && !dimmed) { dimmed = true; setBright(25); }
  }
  if (awake) {
    if (tap) {
      if (screen == Screen::Clock) { go(Screen::Apps); }
      else handleTap(tx0, ty0);
    } else if (M5.BtnA.wasClicked()) {
      if (screen == Screen::Clock) go(Screen::Apps);
      else if (screen == Screen::Apps) { page++; if (page * 4 >= (int)rows.size()) page = 0; draw(); }
    } else if (M5.BtnB.wasClicked()) {
      if (screen == Screen::Clock) go(Screen::Menu);
      else if (screen == Screen::Apps || screen == Screen::Menu) go(Screen::Clock);
      else if (screen == Screen::Detail) go(Screen::Apps);
      else if (screen == Screen::Diag) go(Screen::Menu);
      else if (screen == Screen::Result) { pendingBoot = -1; go(Screen::Apps); }
    }
    if (screen == Screen::Clock) {   // 分が変わったら描き直す
      struct tm tm;
      localTm(tm);
      if (tm.tm_min != lastMinute) { lastMinute = tm.tm_min; drawClock(); }
    }
  }
  delay(15);
}
