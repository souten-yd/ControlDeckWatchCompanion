#include <algorithm>
// ControlDeck コンパニオン（M5Stack StopWatch / C152）。
// 待ち受け（時刻・要対応）→ 押して話す → 返事の表示と読み上げ。設計: docs/design.md
// M5OS の ELF アプリとして動く（入口は M5BootLoader の apps/companion/entry.cpp が setup/loop を呼ぶ）。本体の版（env m5-stopwatch-launcher）も同じソース。
// Wi-Fi・ControlDeck の登録と更新は OS の仕事: 自分の AP・設定ページ・OTA は持たない（0.6.0）。
#include <M5Unified.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <esp_core_dump.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <sys/time.h>
#include <time.h>
#include <functional>
#include <vector>
#include "net.h"
#include "rain.h"
#include "mascot.h"
#include "CoreS3Stage.h"
#include "spoken_cue.h"
// shim（正本は M5BootLoader の shim/。まるごと写した物で、ここでは直さない）
#include "launcher_shim.h"    // 名乗り・戻る
#include "Board.h"
#include "ConversationVad.h"
#include "launcher_keys.h"    // 設定を開く物理ボタン（A+B の長押し）・USB から押す仮想のボタンとタップ
#include "launcher_touch.h"   // OS が保存したタッチの補正
#include "store.h"

namespace {
constexpr int W = board::logicalSize, CX = W / 2, CY = W / 2;
constexpr int ROWS = 7, ROW_H = 40, ROW_Y0 = 84;
constexpr int MAX_MSGS = 8;
constexpr uint32_t MIC_RATE = 16000;
constexpr size_t MAX_REC_SAMPLES = MIC_RATE * 20;   // 録音は 20 秒まで（PSRAM 640KB）
constexpr size_t MIC_CHUNK = 1024;   // 64ms。相棒の絵を描く間もマイクの受け皿（2 つ）が尽きないよう 0.4.x の 512 から倍にした
constexpr uint32_t WIFI_OFF_MS = 15000, STATUS_EVERY_MS = 300000, STATUS_WAIT_MS = 30000;

enum class Mode { Idle, Reader, Setup, News, Map, MapList, Approve, Menu };

Settings cfg;
M5Canvas cv(&M5.Display);
M5Canvas wide(&M5.Display);
bool wideReady = false;
board::FrameLayout frameLayout;
board::Viewport viewport = board::fit(W, W);
bool touchInViewport = false;
Mode mode = Mode::Idle;
bool wideWorkspace() {
  return wideReady && (mode == Mode::Idle || mode == Mode::Menu || mode == Mode::Setup);
}
net::Status st;
struct Msg { String role, text; };
Msg msgs[MAX_MSGS];
int msgCount = 0, msgIndex = 0, page = 0;
std::vector<String> lines;
bool historyLoaded = false, screenOn = true, dimmed = false;
uint32_t lastActive = 0, lastStatusAt = 0, lastNetUse = 0, lastDraw = 0;
int connState = 0;  // 0 未確認 1 良好 2 失敗 3 鍵が無効
bool talkRequestedByButton = false;
bool conversationActive = false;
bool conversationRunning = false;  // keep the text-free rendering until an in-flight request returns
void drawConversation(rain::St s, bool micOpen, float mouth, float level,
                      const String *line1 = nullptr, const String *line2 = nullptr,
                      const spoken::Cue *captionCue = nullptr);
bool conversationStop();
bool talkCancelled = false;   // 録音の途中で A+B（設定を開く操作）になった: 送らずにやめる

// ---- Noesis のニュースと知識の地図（0.4.0）
constexpr int MAX_NEWS = 8, MAX_NB = 12, NB_ROWS = 6;
constexpr uint32_t NEWS_KEEP_MS = 300000, BROWSE_IDLE_MS = 40000;
net::NewsItem news[MAX_NEWS];
int newsCount = 0, newsIndex = 0, newsTitleLines = 0;
uint32_t newsAt = 0;
uint8_t *mapPng = nullptr;     // 今出している地図の PNG（PSRAM。出し直しに使う。待ち受けへ戻るとき捨てる）
size_t mapLen = 0;
long mapCenter = 0;
net::Neighbor nbs[MAX_NB];
int nbCount = 0, nbPage = 0;
String nbCenterName;

// ---- 承認と裏の仕事（#984）。state が approval なら「はい／いいえ」の画面、accepted なら裏で続く
String apId, apText, apNotified;   // 承認待ち（id が空なら無い）・知らせ済みの id
bool bgPending = false;            // 裏の仕事の結果待ち（待つあいだは状態を 30 秒ごとに見る）
bool readyNotified = false;
int32_t psramBad = -1;     // PSRAM の自己試験の結果（psramSelfTest。合わない語の数・-1 は未実施）

// ---- 設定（A+B を 0.8 秒押し続ける＝M5OS の全アプリ共通。launcher_keys.h）
enum class MenuView { List, Info, Confirm, Models, Voices, Look };
MenuView menuView = MenuView::List;
int menuPage = 0;
String infoRows[7];
// 設定の項目（上から）。Wi-Fi・登録・更新は OS の仕事なので、ここには案内と「ホームへ戻る」だけを置く
enum MenuItem { MI_CONVERSATION, MI_LOOK, MI_INFO, MI_BRIGHT, MI_VOLUME, MI_DIM, MI_LLM, MI_VOICE, MI_SPEED, MI_DIAG, MI_SHOT, MI_GUIDE, MI_HOME, MENU_ITEMS };
constexpr int MENU_ROWS = 6;
// 使う LLM（0.4.3）。一覧は設定アプリで開いたときだけ取る
constexpr int MAX_LLM = 18;
net::LlmChoice llms[MAX_LLM];
int llmCount = 0, llmPage = 0;
String llmCurrent;
// 読み上げの声（0.4.4）。一覧は設定アプリで開いたときだけ取る。選ぶと試しの文を鳴らし「これにする／戻る」で確定
constexpr int MAX_VOICE = 14;
net::VoiceChoice voices[MAX_VOICE];
int voiceCount = 0, voicePage = 0, voicePick = -1;
String voiceCurrent;
const uint8_t BRIGHT_LV[5] = {30, 60, 100, 140, 200};
const uint8_t VOLUME_LV[5] = {40, 90, 140, 200, 255};
const uint16_t DIM_LV[5] = {5, 12, 30, 60, 120};   // 暗くなるまでの秒。画面を消すのは +33 秒（既定 12→45 の比）
uint32_t dimMs() { return (uint32_t)cfg.dimSec * 1000; }
uint32_t sleepMs() { return (uint32_t)cfg.sleepSec * 1000; }
int brightVal() { return BRIGHT_LV[constrain((int)cfg.bright, 1, 5) - 1]; }

// ---- 診断（ControlDeck へ状態の更新のついでに送る。docs/design-companion-stopwatch.md 8 章）
struct ErrEntry {
  uint32_t t;
  char m[80];
};
ErrEntry *errRing = nullptr;   // 50 件（4.2KB）。初めて使うときに PSRAM に取る（大きな静的な配列を置かない）
int errCount = 0;           // 入れた総数（リングは古いものから上書き）
struct DiagState {
  uint32_t wifiConnectMs = 0;
  int wifiFail = 0;
  uint32_t recMs = 0;
  int recPeak = 0;
  int recSent = -1;         // -1 まだ / 0 失敗 / 1 成功
  int playOk = -1;
  int playChunksOk = 0, playChunksTotal = 0;
  String panicJson;         // 起動時に読んだ前回のクラッシュの要約（送ったら消す）
  // 状態の取得（GET /status）の呼び出しの記録（0.5.1）。0.5.0 の実機で status と diag が呼ばれなくなった件の診断
  int statusTries = 0, statusNetFail = 0, statusFail = 0, statusOk = 0;
  uint32_t statusLastTryAt = 0, statusLastOkAt = 0;
  int shotTries = 0, shotOk = 0;   // 画面の写しの記録（0.5.2）
  String shotLast;
} dg;
uint32_t nextStatusTry = 0;   // 状態の取得を次に試してよい時刻（失敗しても 30 秒おきに試し直す）
// 相棒の画面の描画時間（0.5.0）。1 コマ＝塗る・重ねる・転送までの ms。診断の ui に出す
struct UiStat {
  uint32_t frames = 0, totalMs = 0, maxMs = 0, pushMs = 0;
  uint32_t firstAt = 0, lastAt = 0;
  uint32_t draws = 0;       // 相棒を描いたコマの数（待ち受け・会話の全部）
} ui;
bool shotPending = false;
// 裏のタスク（runBg）のスタックの残りの最小（バイト）。診断と perf に出す。4KB を切ったらスタックを増やす
volatile uint32_t bgStackMin = 0xFFFFFFFFu;

void logErr(const String &text) {
  if (!errRing) errRing = (ErrEntry *)heap_caps_calloc(50, sizeof(ErrEntry), MALLOC_CAP_SPIRAM);
  if (!errRing) return;
  ErrEntry &e = errRing[errCount % 50];
  e.t = millis() / 1000;
  strlcpy(e.m, text.c_str(), sizeof(e.m));
  errCount++;
}

const char *resetName() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "poweron";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "int_wdt";
    case ESP_RST_TASK_WDT: return "task_wdt";
    case ESP_RST_WDT: return "wdt";
    case ESP_RST_DEEPSLEEP: return "deepsleep";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return "other";
  }
}

void readCoredump() {
  size_t addr = 0, size = 0;
  if (esp_core_dump_image_get(&addr, &size) != ESP_OK || !size) return;   // 無い。中身の検査は下の get_summary がする
  auto *sum = (esp_core_dump_summary_t *)calloc(1, sizeof(esp_core_dump_summary_t));
  if (!sum) return;
  if (esp_core_dump_get_summary(sum) == ESP_OK) {
    JsonDocument d;
    d["task"] = (const char *)sum->exc_task;
    char pc[12];
    snprintf(pc, sizeof(pc), "0x%08x", (unsigned)sum->exc_pc);
    d["pc"] = pc;
    JsonArray bt = d["bt"].to<JsonArray>();
    for (uint32_t i = 0; i < sum->exc_bt_info.depth && i < 12; i++) {
      char a[12];
      snprintf(a, sizeof(a), "0x%08x", (unsigned)sum->exc_bt_info.bt[i]);
      bt.add(a);
    }
    serializeJson(d, dg.panicJson);
  }
  free(sum);
}

const uint16_t C_BG = 0x0000, C_FG = 0xFFFF, C_DIM = 0x7BEF, C_ACCENT = 0x07FF, C_WARN = 0xFD20, C_ERR = 0xF800, C_OK = 0x07E0;

// ---------------------------------------------------------------- 時計

void setClock(uint32_t epoch, int offsetMin) {
  struct timeval tv = {(time_t)epoch, 0};
  settimeofday(&tv, nullptr);
  cfg.tzMin = offsetMin;
  store::save(cfg);
  if (M5.Rtc.isEnabled()) {
    time_t t = epoch;
    struct tm tmv;
    gmtime_r(&t, &tmv);
    M5.Rtc.setDateTime(&tmv);   // RTC は UTC で持つ
  }
}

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

bool clockKnown() { return time(nullptr) > 1735689600; }  // 2025-01-01 以降

void localTm(struct tm &out) {
  time_t t = time(nullptr) + (time_t)cfg.tzMin * 60;
  gmtime_r(&t, &out);
}

// ---------------------------------------------------------------- 文字の折り返し（丸い画面の弦の幅に合わせる）

int rowWidth(int row) {
  int top = ROW_Y0 + row * ROW_H, bottom = top + ROW_H - 4;
  auto chord = [](int y) {
    int dy = y - CY;
    int r = CX - 4;
    return 2.0f * sqrtf((float)max(0, r * r - dy * dy));
  };
  return (int)min(chord(top), chord(bottom)) - 32;
}

int utf8Len(uint8_t c) { return c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 4; }

void layoutMore(const String &text) {
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  String cur;
  int row = 0;
  size_t i = 0;
  while (i < text.length()) {
    if (text[i] == '\n') {
      lines.push_back(cur);
      cur = "";
      row = (int)lines.size() % ROWS;
      i++;
      continue;
    }
    int n = utf8Len((uint8_t)text[i]);
    String ch = text.substring(i, i + n);
    if (cur.length() && cv.textWidth(cur + ch) > rowWidth(row)) {
      lines.push_back(cur);
      cur = "";
      row = (int)lines.size() % ROWS;
    }
    cur += ch;
    i += n;
  }
  if (cur.length()) lines.push_back(cur);
}

void layout(const String &text) {
  lines.clear();
  layoutMore(text);
}

int pageCount() { return max(1, ((int)lines.size() + ROWS - 1) / ROWS); }

// ---------------------------------------------------------------- 画面

void rim(float level01) {
  int a0 = 120, span = (int)(300 * constrain(level01, 0.0f, 1.0f));
  cv.drawArc(CX, CY, CX - 1, CX - 5, a0 + 0, a0 + 300, 0x2104);
  if (span > 0) cv.drawArc(CX, CY, CX - 1, CX - 5, a0, a0 + span, level01 < 0.2f ? C_ERR : C_OK);
}

// タッチを読む所はここ 1 つ。OS が保存した補正（cdtouch）をかけてから渡す。USB の試しのタップ（launcher::vtap）は 1 回のクリックとして渡す
m5::touch_detail_t touchNow() {
  int x, y;
  if (launcher::vtapTake(x, y)) {
    m5::touch_detail_t v{};
    v.x = v.prev_x = v.base_x = x;
    v.y = v.prev_y = v.base_y = y;
    v.state = m5::touch_state_t::touch_end;
    return v;
  }
  m5::touch_detail_t t = M5.Touch.getDetail();
  auto logical = [](int sx, int sy, int16_t &lx, int16_t &ly) {
    launcher::touchFix(sx, sy);
    if (wideReady && conversationRunning) {
      lx = sx; ly = sy;
      return board::Rect{0, 0, board::landscape::width, board::landscape::height}.contains(sx, sy);
    }
    if (wideWorkspace()) {
      using namespace board::landscape;
      if (sidePanel.contains(sx, sy)) {
        lx = auxiliaryOffset + sx; ly = sy;
        return true;
      }
      const auto pane = board::fit(height, height);
      lx = constrain(pane.logicalX(sx), 0, W - 1);
      ly = constrain(pane.logicalY(sy), 0, W - 1);
      return pane.contains(sx, sy);
    }
    const bool inside = viewport.contains(sx, sy);
    lx = constrain(viewport.logicalX(sx), 0, W - 1);
    ly = constrain(viewport.logicalY(sy), 0, W - 1);
    return inside;
  };
  const bool inside = logical(t.x, t.y, t.x, t.y);
  logical(t.prev_x, t.prev_y, t.prev_x, t.prev_y);
  logical(t.base_x, t.base_y, t.base_x, t.base_y);
  // Entering the black side bars must not synthesize a tap/hold on the canvas.
  if (t.wasPressed()) touchInViewport = inside;
  if (!touchInViewport || (!inside && !t.isPressed())) t.state = m5::touch_state_t::none;
  if (!t.isPressed()) touchInViewport = false;
  return t;
}

uint32_t lastPushMs = 0;
void present() {
  uint32_t t0 = millis();
  M5.Display.startWrite();
  if (wideWorkspace()) {
    using namespace board::landscape;
    wide.fillSprite(C_BG);
    constexpr float scale = float(height) / W;
    cv.pushRotateZoom(&wide, height / 2.0f, height / 2.0f, 0, scale, scale);
    wide.fillRect(sidePanel.x, 0, sidePanel.w, height, 0x212D);
    wide.setTextDatum(middle_center);
    wide.setFont(&fonts::lgfxJapanGothicP_20);
    wide.setTextColor(0xB59F);
    wide.drawString(mode == Mode::Setup ? "登録" : mode == Mode::Menu ? "設定" : "ホーム", 280, 37);
    const auto button = [](board::Rect r, const char *text) {
      wide.fillRoundRect(r.x, r.y, r.w, r.h, 8, 0x392E);
      wide.setTextColor(C_FG);
      wide.drawString(text, r.x + r.w / 2, r.y + r.h / 2);
    };
    button(sidePrimary, mode == Mode::Menu ? "閉じる" : "設定");
    button(sideSecondary, "ホーム");
    wide.pushSprite(0, 0);
    frameLayout.presentedWide();
  } else if (!board::coreS3) frameLayout.presentSquare([] {}, [] { cv.pushSprite(0, 0); });
  else frameLayout.presentSquare(
    [] { M5.Display.fillScreen(C_BG); },
    [] { cv.pushRotateZoom(viewport.left + viewport.side / 2.0f, viewport.top + viewport.side / 2.0f,
                          0, viewport.zoom(), viewport.zoom()); });
  M5.Display.endWrite();
  lastPushMs = millis() - t0;
}

// ---------------------------------------------------------------- 相棒の画面（0.5.0）
bool rainOn() { return cfg.rain && rain::ready(); }          // 待ち受けに相棒を出す（cfg.rain: 0 なし・1 レイン・2 kizuna・3 こむぎ・4 もじゃまる・5 くるり）
bool rainTalk() { return rainOn() && cfg.talkView; }         // 会話の画面を相棒にする
const uint16_t C_THINK = 0xB59F;                              // 藤色（考え中）

void frameDone(uint32_t t0) {
  uint32_t ms = millis() - t0;
  if (ui.frames == 0) ui.firstAt = t0;
  ui.frames++;
  ui.totalMs += ms;
  ui.pushMs += lastPushMs;
  ui.lastAt = millis();
  if (ms > ui.maxMs) ui.maxMs = ms;
}

// 縁の輪は状態を示す（設計書 4.1）。prog: 0〜1 の進み（負なら無し）
void drawRing(rain::St s, float prog, uint32_t now) {
  const int r0 = CX - 1, r1 = CX - 6;
  using rain::St;
  cv.drawArc(CX, CY, r0, r1, 0, 360, 0x2104);
  switch (s) {
    case St::Rec:
    case St::Speak:
      if (prog > 0) cv.drawArc(CX, CY, r0, r1, 270, 270 + (int)(359 * constrain(prog, 0.0f, 1.0f)), C_ACCENT);
      break;
    case St::Asr:
      for (int k = 0; k < 12; k++) {
        int a = (int)((now / 6) % 360) + k * 30;
        cv.drawArc(CX, CY, r0, r1, a, a + 12, C_ACCENT);
      }
      break;
    case St::Think:
      for (int k = 0; k < 3; k++) {
        int a = (int)((now / 5) % 360) + k * 120;
        cv.drawArc(CX, CY, r0, r1, a, a + 60, C_THINK);
      }
      break;
    case St::Approve:
    case St::Notify:
      cv.drawArc(CX, CY, r0, r1, 0, 360, C_WARN);
      break;
    case St::Error:
      cv.drawArc(CX, CY, r0, r1, 0, 360, C_ERR);
      break;
    case St::Happy:
      cv.drawArc(CX, CY, r0, r1, 0, 360, C_OK);
      break;
    default:
      break;
  }
}

// 状態の小さな飾り（「!」・汗・z・音の弧）
void drawMarks(rain::St s, float level, uint32_t now) {
  if (cfg.rain >= 3) return; // 手続きの相棒（こむぎ・もじゃまる・くるり）は自分で状態の印を描く
  using rain::St;
  if (s == St::Approve) {
    int dy = (int)(3 * sinf(now / 120.0f));
    cv.fillRoundRect(366, 84 + dy, 12, 36, 5, C_WARN);
    cv.fillCircle(372, 136 + dy, 7, C_WARN);
  } else if (s == St::Error) {
    cv.fillCircle(96, 150, 8, 0x5DFF);
    cv.fillTriangle(96, 128, 89, 146, 103, 146, 0x5DFF);
  } else if (s == St::Sleep) {
    cv.setTextColor(C_DIM);
    cv.setFont(&fonts::DejaVu24);
    cv.setTextDatum(middle_center);
    cv.drawString("z", 352 + (int)(3 * sinf(now / 700.0f)), 118);
    cv.setFont(&fonts::DejaVu18);
    cv.drawString("z", 376, 92 + (int)(3 * sinf(now / 600.0f)));
  } else if (s == St::Rec) {
    int n = (int)(level * 4.0f + 0.5f);
    for (int k = 0; k < n && k < 3; k++) {
      cv.drawArc(CX, 200, 168 + k * 14, 172 + k * 14, 160, 200, C_ACCENT);
      cv.drawArc(CX, 200, 168 + k * 14, 172 + k * 14, -20, 20, C_ACCENT);
    }
  }
}

String fitLine(const String &t, int maxW, M5Canvas &surface = cv) {
  String out = t;
  out.replace("\n", " ");
  if (surface.textWidth(out) <= maxW) return out;
  while (out.length() > 3) {
    int n = out.length() - 1;
    while (n > 0 && ((uint8_t)out[n] & 0xC0) == 0x80) n--;
    out.remove(n);
    if (surface.textWidth(out + "…") <= maxW) break;
  }
  return out + "…";
}

// 丸い画面の中で、高さ h の文字の帯（中心 y）がちょうど収まる幅。縁の輪（5px）と余白を引く。PC の見本（tools/host/make_screens.py）も同じ式
int capChord(int y, int h) {
  float dy = abs(y - CY) + h / 2.0f, r = CX - 8;
  return dy >= r ? 0 : (int)(2.0f * sqrtf(r * r - dy * dy)) - 6;
}

// 足元の言葉（1 行目は状態・2 行目は小さく補足）。丸い画面の下の弦に収まる幅に、1 行目は大きい字から順に小さくし
// （24→20→16）、それでも入らなければ省く。subLeft には 2 行目の左端の x を返す（印を置く用）
constexpr int CAP_TITLE_Y = 408, CAP_SUB_Y = 434;
int captionSubY() { return cfg.rain >= 3 ? 413 : CAP_SUB_Y; }
void drawCaption(const String &title, uint16_t color, const String &sub, int *subLeft = nullptr) {
  const int titleY = cfg.rain >= 3 ? 382 : CAP_TITLE_Y;
  const int subY = captionSubY();
  cv.setTextDatum(middle_center);
  cv.setTextColor(color);
  const lgfx::IFont *fs[3] = {&fonts::lgfxJapanGothicP_24, &fonts::lgfxJapanGothicP_20, &fonts::lgfxJapanGothicP_16};
  const int hs[3] = {24, 20, 16};
  int k = 0;
  for (; k < 2; k++) {
    cv.setFont(fs[k]);
    if (cv.textWidth(title) <= capChord(titleY, hs[k])) break;
  }
  cv.setFont(fs[k]);
  cv.drawString(fitLine(title, capChord(titleY, hs[k])), CX, titleY);
  if (subLeft) *subLeft = CX;
  if (sub.length()) {
    const bool compact = cfg.rain >= 3;
    cv.setFont(compact ? &fonts::lgfxJapanGothicP_20 : &fonts::lgfxJapanGothicP_16);
    cv.setTextColor(compact ? C_FG : C_DIM);
    String f = fitLine(sub, capChord(subY, compact ? 20 : 16));
    cv.drawString(f, CX, subY);
    if (subLeft) *subLeft = CX - cv.textWidth(f) / 2;
  }
}

// 読み上げの字幕（0.5.4）。相棒の足元の 2 行（今の title と sub の位置。16px・白）。相棒の絵は y≈399 で切れて下が黒い帯なので、
// 1 行目はその直下（407）・2 行目は 431。丸い画面の弦は下ほど狭いので、1 行目と 2 行目で折り返しの幅が違う（ページ内で行を入れ替えないので成り立つ）
constexpr int SUBT_Y1 = 407, SUBT_Y2 = 431;
int subtitleWidth1() { return capChord(SUBT_Y1, 16) - 4; }
int subtitleWidth2() { return capChord(SUBT_Y2, 16) - 4; }

void drawSubtitle(const String &l1, const String &l2) {
  cv.setTextDatum(middle_center);
  cv.setTextColor(C_FG);
  cv.setFont(&fonts::lgfxJapanGothicP_16);
  cv.drawString(fitLine(l1, capChord(SUBT_Y1, 16)), CX, SUBT_Y1);
  if (l2.length()) cv.drawString(fitLine(l2, capChord(SUBT_Y2, 16)), CX, SUBT_Y2);
}

void pushWideFrame(uint32_t began) {
  const uint32_t t0 = millis();
  M5.Display.startWrite();
  wide.pushSprite(0, 0);
  frameLayout.presentedWide();
  M5.Display.endWrite();
  lastPushMs = millis() - t0;
  frameDone(began);
}

void drawWideStage(rain::St state, uint32_t now, float mouth) {
  using namespace board::landscape;
  wide.fillSprite(C_BG);
  wide.fillRect(status.x, status.y, status.w, status.h, 0x212D);
  cores3stage::draw(wide, state, now, mouth, rain::eyesClosed(now), rain::procKind());
}

void wideText(const String &text, int x, int y, int limit, uint16_t color) {
  wide.setTextDatum(middle_center);
  wide.setFont(&fonts::lgfxJapanGothicP_16);
  wide.setTextColor(color);
  if (text.length()) wide.drawString(fitLine(text, limit, wide), x, y);
}

void wideButton(board::Rect r, const String &text) {
  wide.fillRoundRect(r.x, r.y, r.w, r.h, 8, 0x392E);
  wideText(text, r.x + r.w / 2, r.y + r.h / 2, r.w - 6, C_FG);
}

void wideCaption(const String &line1, const String &line2) {
  using namespace board::landscape;
  wide.fillTriangle(stageX - 8, caption.y + 1, stageX + 8, caption.y + 1, stageX, caption.y - 8, 0xFF9C);
  wide.fillRoundRect(caption.x, caption.y, caption.w, caption.h, 11, 0xFF9C);
  wideText(line1, stageX, caption.y + (line2.length() ? 18 : 29), captionWidth, 0x18E8);
  wideText(line2, stageX, caption.y + 40, captionWidth, 0x18E8);
}

void wideMeter(float level) {
  const int strength = constrain(int(level * 54), 0, 54);
  wide.fillRoundRect(253, 67, 54, 5, 2, 0x4A49);
  if (strength > 0) wide.fillRoundRect(253, 67, strength, 5, 2, 0xFDD1);
}

const char *wideStatus(rain::St state, bool mic) {
  using rain::St;
  if (mic || state == St::Rec) return "聞き取り";
  switch (state) {
    case St::Asr: return "文字変換";
    case St::Think: return "考え中";
    case St::Speak: return "読み上げ";
    case St::Happy: return "応答完了";
    case St::Error: return "通信失敗";
    case St::Approve: return "確認待ち";
    default: return "待機中";
  }
}

// Before either a status change or a playback transition, all CoreS3 frames
// use the same stage. Neither the caption availability nor reply mode moves it.
void drawWideTalk(rain::St state, bool mic, float mouth, float level,
                  const String *line1, const String *line2, const spoken::Cue *cue,
                  const String &detail, bool showStop, bool tapStops = false) {
  const uint32_t now = millis();
  drawWideStage(state, now, mouth);
  wideText(wideStatus(state, mic), 280, 45, 72, mic ? 0xFDD1 : 0xB59F);
  if (mic || state == rain::St::Rec) wideMeter(level);
  if (showStop) wideButton(board::landscape::stop, "停止");
  else if (tapStops) {
    wideText("タップで", 280, 103, 72, C_FG);
    wideText("停止", 280, 123, 72, C_FG);
  }
  if (line1 && line1->length()) {
    wideCaption(*line1, line2 ? *line2 : String());
    if (cue && !cue->visible(millis(), M5.Speaker.isPlaying(0))) {
      drawWideTalk(rain::St::Think, mic, 0, level, nullptr, nullptr, nullptr, detail, showStop, tapStops);
      return;
    }
  } else if (detail.length()) {
    wideText(detail, board::landscape::stageX, 192, board::landscape::captionWidth, C_FG);
  }
  pushWideFrame(now);
}

// 会話の相棒の画面 1 コマ。prog: 輪の進み、level: 録音の音量、open: 読み上げの口の開き。
// subtitle が真なら足元は字幕（title = 1 行目・sub = 2 行目）
void drawTalkScreen(rain::St s, const String &title, uint16_t color, const String &sub, float prog, float level, float open, bool subtitle = false) {
  if (wideReady && cfg.rain >= 3) {
    drawWideTalk(s, s == rain::St::Rec, open, level, subtitle ? &title : nullptr,
                 subtitle ? &sub : nullptr, nullptr, subtitle ? String() : (sub.length() ? sub : title), false);
    return;
  }
  uint32_t t0 = millis();
  cv.fillSprite(C_BG);
  drawRing(s, prog, t0);
  rain::drawBig(cv, s, t0, open);
  drawMarks(s, level, t0);
  if (subtitle) drawSubtitle(title, sub);
  else drawCaption(title, color, sub);
  present();
  frameDone(t0);
}

// Full-screen character conversation. Indicators remain separate from character animation.
constexpr int BUBBLE_TEXT_W = 254;
void drawConversation(rain::St s, bool micOpen, float mouth, float level,
                      const String *line1, const String *line2, const spoken::Cue *captionCue) {
  const uint32_t now = millis();
  if (wideReady) {
    drawWideTalk(s, micOpen, mouth, level, line1, line2, captionCue, "", true);
    return;
  }
  cv.fillSprite(C_BG);
  const int w = cv.width(), h = cv.height();
  const int side = min(w, h);
  auto px = [side](int n) { return n * side / 466; };
  const int x = w / 2;
  cv.drawCircle(x, h / 2, px(220), 0x2104);
  mascot::drawKind(cv, rain::procKind(), w, h, s, now, mouth, rain::eyesClosed(now));
  if (micOpen) {
    const int y = h / 2 - px(171);
    cv.fillCircle(x, y, px(26), 0x3127);
    cv.fillRoundRect(x - px(7), y - px(12), px(14), px(20), px(6), 0xFD0E);
    cv.drawFastHLine(x - px(11), y + px(7), px(22), 0xFD0E);
    cv.drawFastVLine(x, y + px(8), px(9), 0xFD0E);
    if (s == rain::St::Rec) {
      const int strength = constrain((int)(level * 11), 0, 11);
      for (int sign : {-1, 1})
        cv.fillRoundRect(x + sign * px(35) - px(3), y - px(6 + strength), px(6),
                         px(12 + 2 * strength), px(3), 0xFD0E);
    }
  }
  if (line1 && line1->length()) {
    const int top = h / 2 + px(71);
    cv.fillTriangle(x - px(11), top + px(2), x + px(8), top + px(2), x - px(7), top - px(9), 0xFF9C);
    cv.fillRoundRect(x - px(139), top, px(278), px(65), px(14), 0xFF9C);
    cv.setTextDatum(middle_center);
    cv.setTextColor(0x18E8);
    cv.setFont(&fonts::lgfxJapanGothicP_24);
    const bool two = line2 && line2->length();
    cv.drawString(fitLine(*line1, px(BUBBLE_TEXT_W)), x, top + px(two ? 19 : 32));
    if (two) cv.drawString(fitLine(*line2, px(BUBBLE_TEXT_W)), x, top + px(46));
  }
  const int stopY = h / 2 + px(167);
  cv.fillRoundRect(x - px(52), stopY - px(25), px(104), px(50), px(21), 0x392E);
  cv.fillRoundRect(x - px(10), stopY - px(10), px(20), px(20), px(3), C_FG);
  // Drawing text takes time. If the currently submitted chunk ended while
  // composing the canvas, replace this frame before it ever reaches the LCD.
  // The next chunk cannot be submitted until this synchronous draw returns.
  if (line1 && captionCue && !captionCue->visible(millis(), M5.Speaker.isPlaying(0))) {
    drawConversation(rain::St::Think, micOpen, 0, level);
    return;
  }
  present();
  frameDone(now);
}


// 一定の間、相棒の状態を見せる（エラー・承認の知らせ）。押す・タップで早く抜ける。A なら話し直す
void companionHold(rain::St s, const String &title, uint16_t color, const String &sub, uint32_t ms) {
  uint32_t t0 = millis(), last = 0;
  while (millis() - t0 < ms) {
    launcher::update();
    if (M5.BtnA.wasPressed()) {
      talkRequestedByButton = true;
      break;
    }
    if (M5.BtnB.wasPressed() || touchNow().wasClicked()) break;
    if (millis() - last >= 66) {
      last = millis();
      drawTalkScreen(s, title, color, sub, -1, 0, 0);
    } else {
      delay(5);
    }
  }
}

// 通信を別のタスク（コア 0）で行い、待つあいだ呼び出し側（loop のタスク）が tick で絵を動かす。
// M5GFX・M5.update は呼び出し側だけが触る。fn の中では net:: と free だけを使うこと
struct BgJob {
  std::function<void()> fn;
  volatile bool done = false;
};
void bgEntry(void *p) {
  BgJob *j = (BgJob *)p;
  j->fn();
  uint32_t hw = uxTaskGetStackHighWaterMark(nullptr);
  if (hw < bgStackMin) {
    bgStackMin = hw;
    Serial.printf("[bg] stack free min=%u\n", (unsigned)hw);
  }
  j->done = true;
  vTaskDelete(nullptr);
}
void runBg(std::function<void()> fn, std::function<void()> tick) {
  BgJob j;
  j.fn = fn;
  if (xTaskCreatePinnedToCore(bgEntry, "bg", 24576, &j, 1, nullptr, 0) != pdPASS) {
    fn();   // タスクを作れなければ今までどおり止まって待つ
    return;
  }
  while (!j.done) tick();
}

// 待ち受けの相棒の状態: 承認待ち・結果あり・もうすぐ暗くなる（眠る）・ふつう
rain::St idleRainState() {
  using rain::St;
  if (st.ok && apId.length()) return St::Approve;
  if (st.ok && st.unreadReady) return St::Notify;
  if (dimmed || millis() - lastActive > dimMs() * 3 / 4) return St::Sleep;
  return St::Idle;
}

void drawIdleText();

// 接続の状態の言葉。つながらないときは、最後に切れた理由を短く添える（0.5.5。例: つながりません・パスワード違い）
String connLabel() {
  if (connState == 2) {
    int r = net::wifiLastReason();
    String t = net::wifiReasonJa(r);
    if (t.endsWith(" ")) t += String(r);
    if (t.length()) return String("つながりません・") + t;
    return "つながりません";
  }
  return connState == 1 ? "接続中" : connState == 3 ? "鍵が無効です" : "未確認";
}

// 待ち受け（相棒が主役）。時刻は上の縁に小さく。大きな印は出さず、要対応・接続・電池（縁の輪）だけ
void drawIdleRain() {
  uint32_t t0 = millis();
  using rain::St;
  if (wideReady && cfg.rain >= 3) {
    using namespace board::landscape;
    drawWideStage(idleRainState(), t0, 0);
    char timeText[12] = "";
    if (clockKnown()) {
      struct tm t;
      localTm(t);
      snprintf(timeText, sizeof(timeText), "%02d:%02d", t.tm_hour, t.tm_min);
    }
    wideText(timeText, 280, 38, 70, 0xB59F);
    wideButton(sidePrimary, "設定");
    wideButton(sideSecondary, "ホーム");
    const char *hint = st.ok && apId.length() ? "承認待ち・タップで開く" :
                       st.ok && st.unreadReady ? "結果あり・タップで読む" :
                       connState == 3 ? "登録をやり直してください" : "長押しして話す";
    wideText(hint, stageX, 183, captionWidth, C_ACCENT);
    wideText(connLabel(), stageX, 207, captionWidth, C_DIM);
    pushWideFrame(t0);
    return;
  }
  cv.fillSprite(C_BG);
  rim(M5.Power.getBatteryLevel() / 100.0f);
  St rs = idleRainState();
  rain::drawBig(cv, rs, t0, 0);
  drawMarks(rs, 0, t0);
  char buf[40];
  if (clockKnown()) {
    struct tm t;
    localTm(t);
    snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(C_DIM);
    cv.setTextDatum(middle_center);
    cv.drawString(buf, CX, 22);
  }
  if (st.ok && st.attention > 0) {   // 要対応の件数（右上の丸い印）
    cv.fillCircle(386, 120, 20, C_WARN);
    cv.setFont(&fonts::lgfxJapanGothicP_24);
    cv.setTextColor(C_BG);
    cv.setTextDatum(middle_center);
    cv.drawString(String(min(st.attention, 99)), 386, 120);
  }
  // 左右のスワイプの手がかり（ニュース／地図）
  if (cfg.ready() && connState != 3) {
    cv.fillTriangle(24, 233, 38, 223, 38, 243, 0x4208);
    cv.fillTriangle(442, 233, 428, 223, 428, 243, 0x4208);
  }
  String title, sub;
  uint16_t color = C_ACCENT;
  if (st.ok && apId.length()) {
    title = "承認待ち・タップで開く";
    color = C_WARN;
  } else if (st.ok && st.unreadReady) {
    title = "結果あり・タップで読む";
    color = C_WARN;
  } else if (st.ok && st.attention > 0) {
    snprintf(buf, sizeof(buf), "要対応 %d 件", st.attention);
    title = buf;
    color = C_WARN;
  } else {
    title = connState == 3 ? "登録をやり直してください" : "ボタンを押して話す";
  }
  String label = connLabel();
  sub = label;
  if (st.ok && st.jobs > 0) sub += String("  仕事 ") + st.jobs;
  int subLeft = CX;
  drawCaption(title, color, sub, &subLeft);
  cv.fillCircle(subLeft - 11, captionSubY(), 5, connState == 1 ? C_OK : connState == 0 ? C_DIM : C_ERR);
  present();
  frameDone(t0);
}

void drawIdle() {
  if (rainOn()) drawIdleRain();
  else drawIdleText();
}

void drawIdleText() {
  cv.fillSprite(C_BG);
  rim(M5.Power.getBatteryLevel() / 100.0f);
  struct tm t;
  localTm(t);
  char buf[32];
  cv.setTextColor(C_FG);
  cv.setTextDatum(top_center);
  if (clockKnown()) {
    snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
    cv.setFont(&fonts::DejaVu72);
    cv.drawString(buf, CX, 78);
    static const char *wd[] = {"日", "月", "火", "水", "木", "金", "土"};
    snprintf(buf, sizeof(buf), "%d月%d日(%s)", t.tm_mon + 1, t.tm_mday, wd[t.tm_wday]);
    cv.setFont(&fonts::lgfxJapanGothicP_28);
    cv.setTextColor(C_DIM);
    cv.drawString(buf, CX, 170);
  } else {
    cv.setFont(&fonts::lgfxJapanGothicP_28);
    cv.setTextColor(C_DIM);
    cv.drawString("時刻はつなぐと合います", CX, 120);
  }
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  if (st.ok && st.attention > 0) {
    cv.setTextColor(C_WARN);
    snprintf(buf, sizeof(buf), "要対応 %d 件", st.attention);
    cv.drawString(buf, CX, 222);
    if (st.top.length()) {
      cv.setFont(&fonts::lgfxJapanGothicP_24);
      cv.setTextColor(C_FG);
      String top = st.top;
      while (top.length() > 3 && cv.textWidth(top) > 300) top.remove(top.length() - 3);  // UTF-8 の 1 字ぶん
      cv.drawString(top, CX, 262);
    }
  } else if (st.ok) {
    cv.setTextColor(C_OK);
    cv.drawString("要対応なし", CX, 222);
  }
  if (st.ok && st.jobs > 0) {
    cv.setFont(&fonts::lgfxJapanGothicP_24);
    cv.setTextColor(C_ACCENT);
    snprintf(buf, sizeof(buf), "実行中の仕事 %d", st.jobs);
    cv.drawString(buf, CX, 302);
  }
  // 接続の状態（小さな点と言葉）
  String label = connLabel();
  uint16_t color = connState == 1 ? C_OK : connState == 0 ? C_DIM : C_ERR;
  cv.fillCircle(CX - 70, 350, 6, color);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextColor(C_DIM);
  cv.setTextDatum(top_left);
  cv.drawString(label[0] ? label : (connState == 0 ? "未確認" : ""), CX - 56, 338);
  cv.setTextDatum(top_center);
  cv.setTextColor(C_ACCENT);
  if (st.ok && apId.length()) {
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(C_WARN);
    cv.drawString("承認待ち・タップで開く", CX, 376);
    cv.setFont(&fonts::lgfxJapanGothicP_24);
  } else if (st.ok && st.unreadReady) {
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(C_WARN);
    cv.drawString("結果あり・タップで読む", CX, 376);
    cv.setFont(&fonts::lgfxJapanGothicP_24);
  } else {
    cv.drawString(connState == 3 ? "登録をやり直してください" : "ボタンを押して話す", CX, 372);
  }
  if (connState == 3) {   // 鍵が無効: 直し方は設定の「登録のしかた」
    cv.setFont(&fonts::lgfxJapanGothicP_16);
    cv.setTextColor(C_DIM);
    cv.drawString(board::setupLabel, CX, 421);
  } else if (cfg.ready()) {
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(C_DIM);
    if (st.ok && st.modelShort.length()) {       // 今の使う LLM（小さく・上の縁の近く）。クラウドは色を変える
      cv.setFont(&fonts::lgfxJapanGothicP_16);
      cv.setTextColor(st.modelWhere == "cloud" ? C_WARN : C_DIM);
      cv.drawString(String(st.modelWhere == "cloud" ? "外 " : "") + st.modelShort, CX, 52);
      cv.setFont(&fonts::lgfxJapanGothicP_20);
      cv.setTextColor(C_DIM);
    }
    cv.drawString("← ニュース　地図 →", CX, 398);   // 左右のスワイプ
    cv.setFont(&fonts::lgfxJapanGothicP_16);
    cv.drawString(board::settingsLabel, CX, 421);
  }
  present();
}

void drawReader() {
  cv.fillSprite(C_BG);
  rim(M5.Power.getBatteryLevel() / 100.0f);
  const Msg &m = msgs[msgIndex];
  bool isErr = m.role == "error", isMe = m.role == "user";
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextDatum(top_center);
  cv.setTextColor(isErr ? C_ERR : isMe ? C_ACCENT : C_OK);
  char head[48];
  snprintf(head, sizeof(head), "%s %d/%d", isErr ? "エラー" : isMe ? "あなた" : "アシスタント", msgIndex + 1, msgCount);
  cv.drawString(head, CX, 40);
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  cv.setTextColor(C_FG);
  cv.setTextDatum(top_left);
  for (int r = 0; r < ROWS; r++) {
    int idx = page * ROWS + r;
    if (idx >= (int)lines.size()) break;
    int w = rowWidth(r);
    cv.drawString(lines[idx], CX - w / 2, ROW_Y0 + r * ROW_H);
  }
  cv.setTextDatum(top_center);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextColor(C_DIM);
  char foot[32];
  snprintf(foot, sizeof(foot), "%s%d/%d", pageCount() > 1 ? "▼ " : "", page + 1, pageCount());
  cv.drawString(foot, CX, 392);
  present();
}

void drawNews() {
  cv.fillSprite(C_BG);
  rim(M5.Power.getBatteryLevel() / 100.0f);
  const net::NewsItem &n = news[newsIndex];
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextDatum(top_center);
  cv.setTextColor(C_ACCENT);
  char head[32];
  snprintf(head, sizeof(head), "ニュース %d/%d", newsIndex + 1, newsCount);
  cv.drawString(head, CX, 40);
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  cv.setTextDatum(top_left);
  for (int r = 0; r < ROWS; r++) {
    int idx = page * ROWS + r;
    if (idx >= (int)lines.size()) break;
    cv.setTextColor(idx < newsTitleLines ? C_FG : C_DIM);   // 見出しは白・要約は薄く
    cv.drawString(lines[idx], CX - rowWidth(r) / 2, ROW_Y0 + r * ROW_H);
  }
  cv.setTextDatum(top_center);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextColor(C_DIM);
  String foot = n.source;
  while (foot.length() > 3 && cv.textWidth(foot) > 150) foot.remove(foot.length() - 3);
  foot += " " + n.when + (pageCount() > 1 ? " ▼" : "");
  cv.drawString(foot, CX, 392);
  present();
}

void drawMap() {
  cv.fillSprite(C_BG);
  if (mapPng) cv.drawPng(mapPng, mapLen, 0, 0);
  present();
}

void drawMapList() {
  cv.fillSprite(C_BG);
  rim(M5.Power.getBatteryLevel() / 100.0f);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextDatum(top_center);
  cv.setTextColor(C_ACCENT);
  String head = nbCenterName;
  while (head.length() > 3 && cv.textWidth(head) > 250) head.remove(head.length() - 3);
  cv.drawString(head, CX, 40);
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  cv.setTextDatum(top_left);
  cv.setTextColor(C_FG);
  for (int r = 0; r < NB_ROWS; r++) {
    int idx = nbPage * NB_ROWS + r;
    if (idx >= nbCount) break;
    String name = nbs[idx].name;
    int w = rowWidth(r);
    while (name.length() > 3 && cv.textWidth(name) > w) name.remove(name.length() - 3);
    cv.drawString(name, CX - w / 2, ROW_Y0 + r * ROW_H);
  }
  cv.setTextDatum(top_center);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextColor(C_DIM);
  int pages = max(1, (nbCount + NB_ROWS - 1) / NB_ROWS);
  char foot[40];
  snprintf(foot, sizeof(foot), "選ぶと移ります %s%d/%d", pages > 1 ? "▼ " : "", nbPage + 1, pages);
  cv.drawString(foot, CX, 392);
  present();
}

void drawApprove() {
  cv.fillSprite(C_BG);
  rim(M5.Power.getBatteryLevel() / 100.0f);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextDatum(top_center);
  cv.setTextColor(C_WARN);
  cv.drawString("確認してください", CX, 40);
  layout(apText);
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  cv.setTextDatum(top_left);
  cv.setTextColor(C_FG);
  for (int r = 0; r < 5 && r < (int)lines.size(); r++) cv.drawString(lines[r], CX - rowWidth(r) / 2, ROW_Y0 + r * ROW_H);
  cv.fillRoundRect(60, 296, 166, 76, 16, 0x8000);    // いいえ（左・赤）
  cv.fillRoundRect(240, 296, 166, 76, 16, 0x0400);   // はい（右・緑）
  cv.setTextDatum(middle_center);
  cv.setTextColor(C_FG);
  cv.drawString("いいえ", 143, 334);
  cv.drawString("はい", 323, 334);
  present();
}

// 読み上げの速さの段（0〜4）。サーバーが 0（既定）を返すときは全体の既定＝3 番目
int voiceSpeedLevel() {
  if (st.voiceSpeed <= 0) return 2;
  int cur = 0;
  for (int k = 0; k < 5; k++)
    if (fabsf(st.voiceSpeed - net::VOICE_SPEEDS[k]) < fabsf(st.voiceSpeed - net::VOICE_SPEEDS[cur])) cur = k;
  return cur;
}

const char *menuLabel(int i, char *buf, size_t n) {
  int vol = 0;
  for (int k = 0; k < 5; k++)
    if (abs((int)cfg.volume - VOLUME_LV[k]) < abs((int)cfg.volume - VOLUME_LV[vol])) vol = k;
  switch (i) {
    case MI_CONVERSATION: return "会話モードを始める";
    case MI_LOOK: return "見た目（相棒）";
    case MI_INFO: return "情報";
    case MI_BRIGHT: snprintf(buf, n, "明るさ  %d/5", cfg.bright); return buf;
    case MI_VOLUME: snprintf(buf, n, "音量  %d/5", vol + 1); return buf;
    case MI_DIM: snprintf(buf, n, "暗くなる  %d 秒", cfg.dimSec); return buf;
    case MI_LLM: snprintf(buf, n, "使う LLM  %s", st.modelShort.length() ? st.modelShort.c_str() : "自動"); return buf;
    case MI_VOICE: snprintf(buf, n, "読み上げの声  %s", st.voiceId.length() ? st.voiceName.c_str() : "既定"); return buf;
    case MI_SPEED: snprintf(buf, n, "速さ  %d/5", voiceSpeedLevel() + 1); return buf;
    case MI_DIAG: return "診断を今すぐ送る";
    case MI_SHOT: return "画面の写しを送る";
    case MI_GUIDE: return "登録のしかた";
    default: return "ホームへ戻る";
  }
}

void drawMenu() {
  cv.fillSprite(C_BG);
  rim(M5.Power.getBatteryLevel() / 100.0f);
  cv.setTextDatum(top_center);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextColor(C_ACCENT);
  if (menuView == MenuView::Confirm) {
    cv.drawString("確認してください", CX, 40);
    cv.setFont(&fonts::lgfxJapanGothicP_28);
    cv.setTextColor(C_FG);
    cv.setTextDatum(top_left);
    layout((String("この声にしますか。") + (voicePick >= 0 ? voices[voicePick].name : String())).c_str());   // 確認は声の切り替えだけ
    for (int r = 0; r < 5 && r < (int)lines.size(); r++) cv.drawString(lines[r], CX - rowWidth(r) / 2, ROW_Y0 + r * ROW_H);
    cv.fillRoundRect(60, 296, 166, 76, 16, 0x8000);
    cv.fillRoundRect(240, 296, 166, 76, 16, 0x0400);
    cv.setTextDatum(middle_center);
    cv.setTextColor(C_FG);
    cv.drawString("戻る", 143, 334);
    cv.drawString("これにする", 323, 334);
  } else if (menuView == MenuView::Voices) {
    cv.drawString("読み上げの声（この時計だけ）", CX, 40);
    cv.setFont(&fonts::lgfxJapanGothicP_28);
    cv.setTextDatum(top_left);
    for (int r = 0; r < MENU_ROWS; r++) {
      int idx = voicePage * MENU_ROWS + r;
      if (idx >= voiceCount) break;
      bool cur = voices[idx].id == voiceCurrent;
      cv.setTextColor(cur ? C_ACCENT : C_FG);
      cv.drawString(String(cur ? "● " : "  ") + voices[idx].name, CX - rowWidth(r) / 2, ROW_Y0 + r * ROW_H);
    }
    cv.setTextDatum(top_center);
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(C_DIM);
    int pages = max(1, (voiceCount + MENU_ROWS - 1) / MENU_ROWS);
    char foot[48];
    snprintf(foot, sizeof(foot), "選ぶと試しに鳴らします  %s%d/%d", pages > 1 ? "▼ " : "", voicePage + 1, pages);
    cv.drawString(foot, CX, 392);
  } else if (menuView == MenuView::Look) {
    cv.drawString("見た目", CX, 40);
    cv.setFont(&fonts::lgfxJapanGothicP_28);
    cv.setTextDatum(top_left);
    cv.setTextColor(C_FG);
    String l0 = String("相棒  ") + (cfg.rain == 5 ? "くるり" : cfg.rain == 4 ? "もじゃまる" : cfg.rain == 3 ? "こむぎ" : cfg.rain == 2 ? "kizuna" : cfg.rain == 1 ? "レイン" : "なし");
    String l1 = String("会話の画面  ") + (cfg.talkView ? "相棒" : "文字");
    cv.drawString(l0, CX - rowWidth(0) / 2, ROW_Y0);
    cv.drawString(l1, CX - rowWidth(1) / 2, ROW_Y0 + ROW_H);
    cv.setTextDatum(top_center);
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(C_DIM);
    cv.drawString("タップで切り替え", CX, 200);
    cv.drawString(cfg.rain ? "待ち受けに相棒が出ます" : "待ち受けは文字になります", CX, 230);
    cv.setFont(&fonts::lgfxJapanGothicP_24);
    cv.drawString("< 戻る(B)", CX, 392);
  } else if (menuView == MenuView::Models) {
    cv.drawString("使う LLM（この時計だけ）", CX, 40);
    cv.setFont(&fonts::lgfxJapanGothicP_28);
    cv.setTextDatum(top_left);
    for (int r = 0; r < MENU_ROWS; r++) {
      int idx = llmPage * MENU_ROWS + r;
      if (idx >= llmCount) break;
      bool cur = llms[idx].id == llmCurrent;
      bool cloud = llms[idx].where == "cloud";
      int w = rowWidth(r), x0 = CX - w / 2;
      String name = String(cur ? "● " : "  ") + llms[idx].name;
      while (name.length() > 3 && cv.textWidth(name) > w - 64) {
        int n = name.length() - 1;
        while (n > 0 && ((uint8_t)name[n] & 0xC0) == 0x80) n--;
        name.remove(n);
      }
      cv.setTextColor(cur ? C_ACCENT : C_FG);
      cv.setFont(&fonts::lgfxJapanGothicP_28);
      cv.drawString(name, x0, ROW_Y0 + r * ROW_H);
      cv.setFont(&fonts::lgfxJapanGothicP_16);      // 手元／クラウドを小さく
      cv.setTextColor(cloud ? C_WARN : C_DIM);
      cv.setTextDatum(top_right);
      cv.drawString(cloud ? "外" : "手元", x0 + w, ROW_Y0 + r * ROW_H + 8);
      cv.setTextDatum(top_left);
    }
    cv.setTextDatum(top_center);
    cv.setFont(&fonts::lgfxJapanGothicP_20);
    cv.setTextColor(C_DIM);
    int pages = max(1, (llmCount + MENU_ROWS - 1) / MENU_ROWS);
    char foot[48];
    snprintf(foot, sizeof(foot), "外=クラウド  %s%d/%d", pages > 1 ? "▼ " : "", llmPage + 1, pages);
    cv.drawString(foot, CX, 392);
  } else if (menuView == MenuView::Info) {
    cv.drawString("情報", CX, 40);
    cv.setTextDatum(top_left);
    cv.setTextColor(C_FG);
    for (int r = 0; r < 7; r++) {
      String row = infoRows[r];
      int w = rowWidth(r);
      while (row.length() > 3 && cv.textWidth(row) > w) {
        int n = row.length() - 1;
        while (n > 0 && ((uint8_t)row[n] & 0xC0) == 0x80) n--;   // UTF-8 の 1 字ぶん
        row.remove(n);
      }
      cv.drawString(row, CX - w / 2, ROW_Y0 - 6 + r * 38);
    }
  } else {
    cv.drawString("設定", CX, 40);
    cv.setFont(&fonts::lgfxJapanGothicP_28);
    cv.setTextDatum(top_left);
    cv.setTextColor(C_FG);
    char buf[40];
    for (int r = 0; r < MENU_ROWS; r++) {
      int idx = menuPage * MENU_ROWS + r;
      if (idx >= MENU_ITEMS) break;
      cv.drawString(menuLabel(idx, buf, sizeof(buf)), CX - rowWidth(r) / 2, ROW_Y0 + r * ROW_H);
    }
    cv.setTextDatum(top_center);
    cv.setFont(&fonts::lgfxJapanGothicP_24);
    cv.setTextColor(C_DIM);
    cv.drawString(menuPage == 0 ? "< 戻る(B)   ▼ 次" : "< 戻る(B)   ▲ 前", CX, 392);
  }
  present();
}

void drawBanner(const char *title, const char *sub, uint16_t color, float level = -1) {
  cv.fillSprite(C_BG);
  rim(M5.Power.getBatteryLevel() / 100.0f);
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  cv.setTextDatum(middle_center);
  cv.setTextColor(color);
  cv.drawString(title, CX, CY - 30);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextColor(C_DIM);
  cv.drawString(sub, CX, CY + 20);
  if (level >= 0) {
    int w = (int)(220 * constrain(level, 0.0f, 1.0f));
    cv.drawRoundRect(CX - 110, CY + 60, 220, 16, 8, C_DIM);
    cv.fillRoundRect(CX - 110, CY + 60, max(w, 4), 16, 8, color);
  }
  present();
}

// 登録の案内（Mode::Setup）。Wi-Fi・ControlDeck の住所・鍵は OS（M5OS）の登録を読むだけなので、ここでは入れられない。
// 未登録なら起動してすぐこの画面になり、タップ・B でホームへ戻る。登録済みなら設定の「登録のしかた」から見られる（タップで戻る）
void drawSetup() {
  const bool ok = cfg.ready();
  cv.fillSprite(C_BG);
  cv.setTextDatum(top_center);
  cv.setFont(&fonts::lgfxJapanGothicP_28);
  cv.setTextColor(ok ? C_ACCENT : C_WARN);
  cv.drawString(ok ? "登録のしかた" : "登録がまだです", CX, 56);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextColor(C_FG);
  cv.drawString("Wi-Fi と ControlDeck の登録は", CX, 106);
  cv.drawString("ホームの画面で行います", CX, 138);
  cv.setFont(&fonts::lgfxJapanGothicP_20);
  cv.setTextColor(C_DIM);
  cv.drawString("1. ホームへ戻り、USB で PC につなぐ", CX, 186);
  cv.drawString("2. ControlDeck の 設定 → アカウント →", CX, 214);
  cv.drawString("コンパニオン機器「USB でつないで登録」", CX, 242);
  String miss;
  if (!cfg.ssid.length()) miss += "Wi-Fi ";
  if (!cfg.url.length()) miss += "住所 ";
  if (!cfg.key.length()) miss += "鍵 ";
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  if (miss.length()) {
    cv.setTextColor(C_WARN);
    cv.drawString(String("未登録: ") + miss, CX, 288);
  } else {
    cv.setTextColor(connState == 3 ? C_ERR : C_OK);
    cv.drawString(connState == 3 ? "鍵が無効です（登録し直す）" : "登録済みです", CX, 288);
  }
  cv.setTextColor(C_ACCENT);
  cv.drawString(ok ? "タップで戻る" : "タップでホームへ戻る", CX, 344);
  cv.setFont(&fonts::lgfxJapanGothicP_16);
  cv.setTextColor(C_DIM);
  cv.drawString("（B ボタンでも）", CX, 380);
  present();
}

void show() {
  if (mode == Mode::Idle) drawIdle();
  else if (mode == Mode::Reader) drawReader();
  else if (mode == Mode::News) drawNews();
  else if (mode == Mode::Map) drawMap();
  else if (mode == Mode::MapList) drawMapList();
  else if (mode == Mode::Approve) drawApprove();
  else if (mode == Mode::Menu) drawMenu();
  else drawSetup();
  lastDraw = millis();
}

// ---------------------------------------------------------------- 画面の電源

void freeMap() {
  if (mapPng) free(mapPng);
  mapPng = nullptr;
  mapLen = 0;
}

void goIdle() {
  freeMap();
  mode = cfg.ready() ? Mode::Idle : Mode::Setup;   // 未登録の間は、待ち受けの代わりに登録の案内
}

void wake() {
  lastActive = millis();
  if (!screenOn) {
    setCpuFrequencyMhz(240);
    M5.Display.wakeup();
    screenOn = true;
  }
  if (dimmed) {
    M5.Display.setBrightness(brightVal());
    dimmed = false;
  }
}

void powerTick() {
  uint32_t idle = millis() - lastActive;
  if (screenOn && !dimmed && idle > dimMs()) {
    M5.Display.setBrightness(20);
    dimmed = true;
  }
  if (screenOn && idle > sleepMs()) {
    M5.Display.sleep();
    screenOn = false;
    goIdle();
  }
  if (net::wifiUp() && millis() - lastNetUse > WIFI_OFF_MS) net::wifiOff();
  if (!screenOn && !net::wifiUp() && getCpuFrequencyMhz() != 80) setCpuFrequencyMhz(80);
}

// ---------------------------------------------------------------- 返事・履歴

void addMsg(const String &role, const String &text) {
  if (role == "error") logErr(text);
  if (msgCount == MAX_MSGS) {
    for (int i = 1; i < MAX_MSGS; i++) msgs[i - 1] = msgs[i];
    msgCount--;
  }
  msgs[msgCount++] = {role, text};
}

void openMsg(int index) {
  msgIndex = constrain(index, 0, max(0, msgCount - 1));
  page = 0;
  layout(msgs[msgIndex].text);
  mode = Mode::Reader;
}

void buzz(int ms, int level = 160) {
  if (!board::coreS3) {
    M5.Power.setVibration(level);
    delay(ms);
    M5.Power.setVibration(0);
  }
}

bool ensureNet(uint32_t timeoutMs) {
  if (!cfg.ready()) return false;   // OS の登録がまだ（空の名前でつなぎに行って待たない）
  setCpuFrequencyMhz(240);
  lastNetUse = millis();
  uint32_t began = millis();
  net::wifiBegin(cfg);
  bool ok = net::wifiWait(timeoutMs);
  if (ok) dg.wifiConnectMs = millis() - began;
  else {
    dg.wifiFail++;
    net::wifiSurveyNow(net::wifiTarget(cfg));   // 同じ名前の AP の数・強さを調べ、画面と診断の理由に使う（5 分に 1 回まで）
  }
  lastNetUse = millis();
  return ok;
}

// OS のホームへ戻る（音を残さない）。更新・登録・ほかのアプリはホームから
[[noreturn]] void backToHome() {
  M5.Speaker.stop();
  M5.Speaker.end();
  launcher::back();
}

// 画面の写し: 画面は必ず `cv`（スプライト）を経由して出すので、今の画面は cv にある。半分に縮めて PNG にする。
// createPng は圧縮器の作業領域（約 300KB）を取るので、取れない（0.5.x の実機で写しが届かなかった原因の疑い）ときは
// 無圧縮の PNG（作業領域なし・約 163KB）を自前で組んで送る。どの段で止まったかと理由は診断（errors・shot）に残す
namespace {
uint32_t crcTable[256];
void crcInit() {
  if (crcTable[1]) return;
  for (uint32_t n = 0; n < 256; n++) {
    uint32_t c = n;
    for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    crcTable[n] = c;
  }
}
uint32_t crcUpdate(uint32_t c, const uint8_t *p, size_t n) {
  for (size_t i = 0; i < n; i++) c = crcTable[(c ^ p[i]) & 0xFF] ^ (c >> 8);
  return c;
}
void put32(uint8_t *o, uint32_t v) { o[0] = v >> 24; o[1] = v >> 16; o[2] = v >> 8; o[3] = v; }

// 16bit（RGB565）のスプライトから、deflate の「無圧縮ブロック」だけの RGB PNG を PSRAM に作る。失敗は nullptr
uint8_t *storedPng(M5Canvas &sp, size_t &outLen) {
  crcInit();
  const int w = sp.width(), h = sp.height();
  const uint16_t *px = (const uint16_t *)sp.getBuffer();
  if (!px || w < 1 || h < 1) return nullptr;
  const size_t rowLen = 1 + (size_t)w * 3, raw = rowLen * h, blocks = (raw + 65534) / 65535;
  const size_t idat = 2 + raw + blocks * 5 + 4, total = 8 + 25 + 12 + idat + 12;
  uint8_t *o = (uint8_t *)ps_malloc(total);
  if (!o) return nullptr;
  size_t n = 0;
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  memcpy(o, sig, 8);
  n = 8;
  auto chunkStart = [&](uint32_t len, const char *type) {
    put32(o + n, len);
    memcpy(o + n + 4, type, 4);
    n += 8;
    return n - 4;   // CRC の対象の始まり（種別から）
  };
  auto chunkEnd = [&](size_t from) {
    put32(o + n, crcUpdate(0xFFFFFFFFu, o + from, n - from) ^ 0xFFFFFFFFu);
    n += 4;
  };
  size_t c0 = chunkStart(13, "IHDR");
  put32(o + n, w); put32(o + n + 4, h);
  o[n + 8] = 8; o[n + 9] = 2; o[n + 10] = 0; o[n + 11] = 0; o[n + 12] = 0;
  n += 13;
  chunkEnd(c0);
  c0 = chunkStart(idat, "IDAT");
  o[n++] = 0x78; o[n++] = 0x01;
  uint32_t a1 = 1, a2 = 0;
  size_t pos = 0;   // 無圧縮の流れ（行ごとに 先頭 1 バイトのフィルタ 0 ＋ RGB）の中の位置
  uint8_t row[1 + 3 * 466];
  size_t blockLeft = 0;
  for (int y = 0; y < h; y++) {
    row[0] = 0;
    for (int x = 0; x < w; x++) {
      uint16_t c = px[(size_t)y * w + x];
      uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
      row[1 + x * 3] = (r << 3) | (r >> 2);
      row[2 + x * 3] = (g << 2) | (g >> 4);
      row[3 + x * 3] = (b << 3) | (b >> 2);
    }
    for (size_t i = 0; i < rowLen; i++) {
      if (blockLeft == 0) {   // 無圧縮ブロックの頭（最後なら BFINAL）
        size_t len = min((size_t)65535, raw - pos);
        o[n++] = pos + len >= raw ? 1 : 0;
        o[n++] = len & 0xFF; o[n++] = len >> 8;
        o[n++] = ~len & 0xFF; o[n++] = (~len >> 8) & 0xFF;
        blockLeft = len;
      }
      o[n++] = row[i];
      a1 = (a1 + row[i]) % 65521;
      a2 = (a2 + a1) % 65521;
      blockLeft--;
      pos++;
    }
  }
  put32(o + n, (a2 << 16) | a1);
  n += 4;
  chunkEnd(c0);
  c0 = chunkStart(0, "IEND");
  chunkEnd(c0);
  outLen = n;
  return o;
}
}  // namespace

// 結果は dg.shotLast（診断の shot.last）にも残す
bool sendScreenshot() {
  dg.shotTries++;
  auto fail = [&](const String &why) {
    dg.shotLast = why;
    logErr("画面の写し: " + why + " (heap " + String(ESP.getFreeHeap()) + " psram " + String(ESP.getFreePsram()) + ")");
    return false;
  };
  auto *presented = frameLayout.last(cv, wide);
  if (!presented || !presented->getBuffer() || presented->width() < 2 || presented->height() < 2)
    return fail("表示された画面がありません");
  M5Canvas small(&M5.Display);
  small.setColorDepth(16);
  small.setPsram(true);
  if (!small.createSprite(presented->width() / 2, presented->height() / 2)) return fail("縮小用の絵を取れません");
  small.fillSprite(0);
  presented->pushRotateZoom(&small, small.width() / 2.0f, small.height() / 2.0f, 0, 0.5f, 0.5f);
  size_t len = 0;
  String how = "png";
  uint8_t *png = (uint8_t *)small.createPng(&len);
  if (!png || len == 0) {
    if (png) free(png);
    how = "stored";   // 圧縮器の作業領域が取れなかった
    png = storedPng(small, len);
  }
  small.deleteSprite();
  if (!png) return fail("PNG を作れません");
  int code = 0;
  bool ok = false;
  if (len >= 200 * 1024) {
    dg.shotLast = how + " " + String((unsigned)len) + "B が大きすぎます";
  } else {
    code = net::postScreenshot(cfg, png, len);
    ok = code == 201;
    dg.shotLast = how + " " + String((unsigned)len) + "B http " + String(code);
  }
  free(png);
  if (ok) {
    dg.shotOk++;
  } else {
    logErr("画面の写しを送れませんでした: " + dg.shotLast);
  }
  return ok;
}

String buildDiag() {
  JsonDocument d;
  d["fw"] = net::FIRMWARE;
  d["uptime_s"] = millis() / 1000;
  d["reset"] = resetName();
  if (dg.panicJson.length()) {
    JsonDocument p;
    deserializeJson(p, dg.panicJson);
    d["panic"] = p;
  }
  JsonObject b = d["battery"].to<JsonObject>();
  b["mv"] = M5.Power.getBatteryVoltage();
  b["pct"] = M5.Power.getBatteryLevel();
  b["charging"] = M5.Power.isCharging();
  JsonObject w = d["wifi"].to<JsonObject>();
  w["rssi"] = WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
  w["connect_s"] = dg.wifiConnectMs / 1000.0f;
  w["fail"] = dg.wifiFail;
  w["last_reason"] = net::wifiLastReason();   // 最後に切れた理由（wifi_err_reason_t。0 は無し）
  {
    const auto &sv = net::wifiSurvey();   // つながらなかった後に調べた周りの様子（-1 は未調査）。パスワードは入らない
    w["same_ssid"] = sv.same;
    w["best_rssi"] = sv.bestRssi;
    w["best_ch"] = sv.bestCh;
    w["auth"] = sv.auth;
  }
  JsonObject m = d["mem"].to<JsonObject>();
  m["heap"] = ESP.getFreeHeap();
  m["heap_min"] = ESP.getMinFreeHeap();
  m["psram"] = ESP.getFreePsram();
  m["psram_bad"] = psramBad;
  JsonObject sc = d["screen"].to<JsonObject>();
  sc["on"] = screenOn;
  sc["dim"] = dimmed;
  sc["mode"] = mode == Mode::Idle ? "idle" : mode == Mode::Reader ? "reader" : mode == Mode::News ? "news" : mode == Mode::Map ? "map" : mode == Mode::MapList ? "maplist" : mode == Mode::Approve ? "approve" : mode == Mode::Menu ? "menu" : "setup";
  JsonObject sg = d["status_calls"].to<JsonObject>();   // 状態の取得の記録（0.5.1）
  sg["tries"] = dg.statusTries;
  sg["ok"] = dg.statusOk;
  sg["net_fail"] = dg.statusNetFail;
  sg["fail"] = dg.statusFail;
  sg["last_try_s_ago"] = dg.statusLastTryAt ? (millis() - dg.statusLastTryAt) / 1000 : -1;
  sg["last_ok_s_ago"] = dg.statusLastOkAt ? (millis() - dg.statusLastOkAt) / 1000 : -1;
  JsonObject sh = d["shot"].to<JsonObject>();   // 画面の写し（0.5.2）。requested は直近の status の頼み
  sh["requested"] = shotPending;
  sh["tries"] = dg.shotTries;
  sh["ok"] = dg.shotOk;
  sh["last"] = dg.shotLast;
  JsonObject u = d["ui"].to<JsonObject>();   // 相棒の画面の描画（0.5.0）。frame_ms は塗る〜転送までの平均
  u["rain"] = rain::ready();
  u["rain_cfg"] = cfg.rain;   // 0 なし・1 レイン・2 kizuna・3 こむぎ・4 もじゃまる・5 くるり
  u["talk_view"] = cfg.talkView;
  u["frames"] = ui.frames;
  if (ui.frames) {
    u["frame_ms"] = (float)ui.totalMs / ui.frames;
    u["push_ms"] = (float)ui.pushMs / ui.frames;
    u["max_ms"] = ui.maxMs;
  }
  JsonObject r = d["rec"].to<JsonObject>();
  r["ms"] = dg.recMs;
  r["peak"] = dg.recPeak;
  r["sent"] = dg.recSent;
  JsonObject pl = d["play"].to<JsonObject>();
  pl["ok"] = dg.playOk;
  pl["chunks_ok"] = dg.playChunksOk;
  pl["chunks"] = dg.playChunksTotal;
  m["bg_stack_min"] = bgStackMin == 0xFFFFFFFFu ? -1 : (int)bgStackMin;   // 裏のタスクのスタックの残りの最小（-1 はまだ動いていない）
  m["loop_stack_min"] = (int)uxTaskGetStackHighWaterMark(nullptr);
  d["ota"] = "os";   // 更新は OS の目録から（自分では入れない）
  JsonArray errs = d["errors"].to<JsonArray>();
  int n = errRing ? min(errCount, 50) : 0;
  for (int i = max(0, errCount - n); i < errCount; i++) {
    JsonObject e = errs.add<JsonObject>();
    e["t"] = errRing[i % 50].t;
    e["m"] = errRing[i % 50].m;
  }
  String out;
  serializeJson(d, out);
  while (out.length() > 7500 && errs.size() > 0) {   // 大きすぎたら古いエラーから落とす
    errs.remove(0);
    out = "";
    serializeJson(d, out);
  }
  return out;
}

// 結果・承認の知らせ。承認は画面を開いて振動、結果は待ち受けに印を出して振動（M5 StopWatch には振動がある）
void notifyUnread() {
  bgPending = st.unreadPending;
  apId = st.approvalId;
  apText = st.approvalText;
  if (apId.length() && apId != apNotified) {
    apNotified = apId;
    wake();
    freeMap();
    mode = Mode::Approve;
    buzz(200);
    show();
  } else if (!apId.length()) {
    apNotified = "";
  }
  if (st.unreadReady && !readyNotified) {
    readyNotified = true;
    wake();
    buzz(200);
    if (mode == Mode::Idle) show();
  } else if (!st.unreadReady) {
    readyNotified = false;
  }
}

void refreshStatus(bool force = false, bool quiet = false) {
  if (!cfg.ready()) return;
  if (!force && lastStatusAt && millis() - lastStatusAt < STATUS_EVERY_MS) return;
  dg.statusTries++;
  dg.statusLastTryAt = millis();
  if (!ensureNet(12000)) {
    connState = 2;
    dg.statusNetFail++;
    logErr("状態の取得: Wi-Fi につながらず");
    return;
  }
  net::Status s = net::status(cfg);
  lastNetUse = millis();
  lastStatusAt = millis();
  if (s.ok) {
    st = s;
    connState = 1;
    dg.statusOk++;
    dg.statusLastOkAt = millis();
    if (s.now > 1735689600) setClock(s.now, s.utcOffsetMin);
    notifyUnread();
    if (quiet) return;     // 結果待ちの 30 秒ごとの見張りは、知らせの確認だけ（診断・更新・履歴は 5 分の通常の更新で）
    if (!historyLoaded) {
      net::Message tmp[MAX_MSGS];
      int n = net::history(cfg, tmp, MAX_MSGS);
      msgCount = 0;
      for (int i = 0; i < n; i++) addMsg(tmp[i].role, tmp[i].text);
      historyLoaded = true;
    }
    shotPending = s.shotRequested;
    if (net::postDiag(cfg, buildDiag()) && dg.panicJson.length()) {
      dg.panicJson = "";
      esp_core_dump_image_erase();   // 送れたので消す（次は別のクラッシュだけを報告する）
    }
  } else {
    dg.statusFail++;
    logErr(String("状態の取得に失敗: ") + s.status + " " + s.error);
    connState = s.status == 401 || s.status == 403 ? 3 : 2;
    st.ok = false;
    if (connState == 3) {
      addMsg("error", s.error);
    }
  }
}

// ---------------------------------------------------------------- 録音・送信・読み上げ

float levelOf(const int16_t *p, size_t n) {
  int32_t peak = 0;
  for (size_t i = 0; i < n; i++) peak = max(peak, (int32_t)abs((int)p[i]));
  return min(1.0f, peak / 12000.0f);
}

bool micFailed = false;   // 直前の record でマイクを開けなかった

template <typename Held>
size_t record(int16_t *buf, Held held) {
  micFailed = false;
  // 読み上げの直後にすぐ押すと、スピーカーの終わりが済む前にマイクを開いて失敗する。終わるのを待ち、開けなければ少し置いて 3 回まで試す
  uint32_t until = millis() + 300;
  while (M5.Speaker.isPlaying() && millis() < until) delay(2);
  M5.Speaker.end();
  bool opened = false;
  for (int i = 0; i < 3 && !opened; i++) {
    if (i) delay(80);
    opened = M5.Mic.begin();
  }
  if (!opened) {
    micFailed = true;
    return 0;
  }
  size_t idx = 0;
  uint32_t shown = 0, start = millis();
  while (held() && idx + MIC_CHUNK <= MAX_REC_SAMPLES) {
    launcher::update();
    if (M5.Mic.isRecording() < 2) {
      M5.Mic.record(buf + idx, MIC_CHUNK, MIC_RATE);
      idx += MIC_CHUNK;
    }
    if (millis() - shown > 90 && idx >= 2 * MIC_CHUNK) {
      shown = millis();
      char sub[32];
      snprintf(sub, sizeof(sub), "%.1f 秒（離すと送ります）", (millis() - start) / 1000.0f);
      float lv = levelOf(buf + idx - 2 * MIC_CHUNK, MIC_CHUNK);
      if (rainTalk()) drawTalkScreen(rain::St::Rec, "聞いています", C_ACCENT, sub, (millis() - start) / 20000.0f, lv, 0);
      else drawBanner("聞いています", sub, C_ACCENT, lv);
    }
    delay(1);
  }
  uint32_t guard = millis();
  while (M5.Mic.isRecording() && millis() - guard < 500) delay(2);
  M5.Mic.end();
  return idx;
}

// 区切りを 1 つ取る関数（番号 → PCM・字幕の文字。総数が分かれば total に入れる。失敗は nullptr と err。古いサーバーは字幕が空）
using ChunkFetch = std::function<int16_t *(int, size_t &, uint32_t &, int &, String &, String &)>;

// 字幕。区切りの文字を、今の字体で幅に収まる行へ折り返す（UTF-8 の字ごと。句読点・閉じ括弧は行の頭に来ない）。
// 2 行 1 組を「ページ」とし、pageEnd[k] はページ k の終わりまでの文字数（再生の進みで行を送るための目盛り）
struct Subtitle {
  std::vector<String> lines;
  std::vector<int> pageEnd;
  int total = 0;
  int pages() const { return (int)pageEnd.size(); }
  // 再生の進み（0〜1）で出すページ。文字数に比例して送る（長い行・短い行で速さがずれない）
  int pageAt(float prog) const {
    if (pageEnd.empty()) return 0;
    int at = (int)(constrain(prog, 0.0f, 0.999f) * total);
    for (int k = 0; k < pages(); k++)
      if (at < pageEnd[k]) return k;
    return pages() - 1;
  }
  const String &line(int page, int n) const {
    static const String none;
    int i = page * 2 + n;
    return i < (int)lines.size() ? lines[i] : none;
  }
};


void buildSubtitle(Subtitle &sub, const String &text, int maxW1, int maxW2) {   // 偶数行は maxW1・奇数行は maxW2
  sub.lines.clear();
  sub.pageEnd.clear();
  sub.total = 0;
  String t = text;
  t.replace("\n", " ");
  String cur;
  int curW = 0, chars = 0;
  std::vector<int> lineChars;
  size_t i = 0;
  while (i < t.length()) {
    int n = min((int)utf8Len((uint8_t)t[i]), (int)(t.length() - i));
    String ch = t.substring(i, i + n);
    i += n;
    int w = cv.textWidth(ch);
    bool hang = ch == "、" || ch == "。" || ch == "，" || ch == "．" || ch == "！" || ch == "？" || ch == "」" || ch == "』" || ch == "）" || ch == "," || ch == "." || ch == "!" || ch == "?" || ch == ")";
    if (curW + w > (sub.lines.size() % 2 ? maxW2 : maxW1) && cur.length() && !hang) {
      sub.lines.push_back(cur);
      lineChars.push_back(chars);
      cur = "";
      curW = 0;
      chars = 0;
    }
    if (!cur.length() && ch == " ") continue;   // 行の頭の空白は捨てる
    cur += ch;
    curW += w;
    chars++;
  }
  if (cur.length()) {
    sub.lines.push_back(cur);
    lineChars.push_back(chars);
  }
  int run = 0;
  for (size_t k = 0; k < lineChars.size(); k++) {
    run += lineChars[k];
    if (k % 2 == 1 || k + 1 == lineChars.size()) sub.pageEnd.push_back(run);
  }
  sub.total = run;
}

// 相棒なしの読み上げの字幕画面（今の表示に文字を出す）。2 行・24px
void drawPlainSubtitle(const char *title, const String &l1, const String &l2) {
  cv.fillSprite(C_BG);
  rim(M5.Power.getBatteryLevel() / 100.0f);
  cv.setTextDatum(middle_center);
  cv.setFont(&fonts::lgfxJapanGothicP_20);
  cv.setTextColor(C_ACCENT);
  cv.drawString(title, CX, CY - 64);
  cv.setFont(&fonts::lgfxJapanGothicP_24);
  cv.setTextColor(C_FG);
  cv.drawString(fitLine(l1, capChord(CY - 14, 24)), CX, CY - 14);
  if (l2.length()) cv.drawString(fitLine(l2, capChord(CY + 22, 24)), CX, CY + 22);
  present();
}

// 読み上げ。次の区切りを取りながら鳴らす。ボタン B・タップで止める。A を押したら話し直す（talkRequestedByButton）
// showUi（会話・ニュース）なら、画面が相棒のとき相棒が声の大きさに合わせて口を動かし、足元に今鳴らしている区切りの字幕を出す
// （サーバーが X-Chunk-Text を付けたとき。2 行に収まらなければ再生の進みで行を送る。付けない古いサーバーは、会話は返事の全文 caption の
// 1 行目・ニュースは「読み上げ中」だけ）。相棒でない画面は、ニュースだけ今の表示に字幕を出す（会話は返事の全文が画面にある）。
// 区切りの取得は別のタスクで行い、待つあいだも絵と入力を回す
void speakWith(ChunkFetch fetch, int total, uint32_t rate, const String *caption = nullptr, bool showUi = false) {
  const bool rainUi = (showUi && rainTalk()) || conversationRunning;
  const bool plainUi = showUi && !rainUi && !caption;   // 相棒なしのニュース
  M5.Speaker.begin();
  M5.Speaker.setVolume(cfg.volume);
  int16_t *cur = nullptr;
  size_t curN = 0;
  String err, curText, nextText;
  bool stop = false;
  const int16_t *shown = nullptr;   // 口パクが見ている区切り（鳴らしている最中だけ）
  size_t shownN = 0;
  uint32_t shownRate = 0;
  spoken::Cue cue;
  uint32_t playAt = 0, lastFrame = 0;
  int doneChunks = 0;
  Subtitle sub;           // 鳴らしている区切りの字幕
  int plainPage = -1;     // 相棒なしの画面に出したページ
  dg.playChunksOk = 0;
  dg.playChunksTotal = total;
  dg.playOk = 1;
  // 入力と絵。取得を待つあいだも、鳴らしているあいだも同じ物を呼ぶ
  auto pump = [&]() {
    launcher::update();
    if (conversationRunning) {
      if (!stop && conversationStop()) {
        stop = true;
        M5.Speaker.stop();  // Stop now, including while the next segment is being fetched.
        drawConversation(rain::St::Idle, false, 0, 0);
      }
      if (stop) { delay(5); return; }
    } else if (M5.BtnA.wasPressed()) {
      talkRequestedByButton = true;
      stop = true;
    }
    if (!conversationRunning && (M5.BtnB.wasPressed() || touchNow().wasClicked())) stop = true;
    if ((rainUi || plainUi) && millis() - lastFrame >= 66) {
      lastFrame = millis();
      float open = 0, frac = 0;
      const bool playing = shown && M5.Speaker.isPlaying(0);
      if (shown && (!conversationRunning || playing)) {
        uint32_t el = millis() - playAt;
        open = rain::openness(shown, shownN, shownRate, el > 70 ? el - 70 : 0);   // 出力の遅れぶん少し前を見る
        frac = shownRate && shownN ? (float)el / (shownN * 1000.0f / shownRate) : 0;      // この区切りの再生の進み
      }
      int page = shown && sub.pages() ? sub.pageAt(frac) : 0;
      if (conversationRunning) {
        const bool captionNow = sub.pages() && cue.visible(lastFrame, playing);
        const int currentPage = captionNow ? sub.pageAt(cue.progress(lastFrame)) : 0;
        drawConversation(playing ? rain::St::Speak : rain::St::Think, false, open, 0,
                         captionNow ? &sub.line(currentPage, 0) : nullptr,
                         captionNow ? &sub.line(currentPage, 1) : nullptr, captionNow ? &cue : nullptr);
      } else if (rainUi && wideReady && cfg.rain >= 3) {
        const bool captionNow = sub.pages() && cue.visible(lastFrame, playing);
        const int p = captionNow ? sub.pageAt(cue.progress(lastFrame)) : 0;
        drawWideTalk(playing ? rain::St::Speak : rain::St::Think, false, open, 0,
                     captionNow ? &sub.line(p, 0) : nullptr, captionNow ? &sub.line(p, 1) : nullptr,
                     captionNow ? &cue : nullptr, "", false, true);
      } else if (rainUi) {
        float prog = total > 0 ? (float)doneChunks / total : 0;
        if (shown && sub.pages())
          drawTalkScreen(rain::St::Speak, sub.line(page, 0), C_FG, sub.line(page, 1), prog, 0, open, true);
        else if (caption)
          drawTalkScreen(shown ? rain::St::Speak : rain::St::Happy, shown ? *caption : String("答えが来ました"), C_FG, shown ? String() : String("読み上げの用意中"), prog, 0, open);
        else
          drawTalkScreen(shown ? rain::St::Speak : rain::St::Happy, shown ? String("読み上げ中") : String("読み上げます"), C_FG, shown ? String() : String("要約を合成しています"), prog, 0, open);
      } else if (shown && sub.pages() && page != plainPage) {
        plainPage = page;
        drawPlainSubtitle("読み上げ中", sub.line(page, 0), sub.line(page, 1));
      }
    } else {
      delay(rainUi ? 3 : 5);
    }
  };
  auto bg = [&](std::function<void()> fn) {
    if (rainUi) runBg(fn, pump);
    else fn();
  };
  // 区切りの字幕を折り返す（鳴らし始めてすぐ。主のタスクだけが画面の字体を触る）
  auto layout = [&](const String &text) {
    sub.lines.clear();
    sub.pageEnd.clear();
    sub.total = 0;
    plainPage = -1;
    if (!(rainUi || plainUi) || !text.length()) return;
    if (wideReady && (conversationRunning || (rainUi && cfg.rain >= 3))) {
      cv.setFont(&fonts::lgfxJapanGothicP_16);
      buildSubtitle(sub, text, board::landscape::captionWidth - 16, board::landscape::captionWidth - 16);
    } else if (conversationRunning) {
      cv.setFont(&fonts::lgfxJapanGothicP_24);
      buildSubtitle(sub, text, BUBBLE_TEXT_W - 24, BUBBLE_TEXT_W - 24);
    } else if (rainUi) {
      cv.setFont(&fonts::lgfxJapanGothicP_16);
      buildSubtitle(sub, text, subtitleWidth1(), subtitleWidth2());
    } else {
      cv.setFont(&fonts::lgfxJapanGothicP_24);
      buildSubtitle(sub, text, capChord(CY - 14, 24) - 8, capChord(CY + 22, 24) - 8);
    }
  };
  bg([&] { cur = fetch(0, curN, rate, total, err, curText); });
  dg.playChunksTotal = total;
  if (!cur) {
    dg.playOk = 0;
    logErr("読み上げの取得に失敗: " + err);
  }
  for (int i = 0; i < total && cur && !stop; i++) {
    if (conversationRunning) layout(curText);
    if (!M5.Speaker.playRaw(cur, curN, rate, false, 1, 0, true)) {
      dg.playOk = 0;
      logErr("スピーカーの再生を開始できません");
      if (conversationRunning) drawConversation(rain::St::Error, false, 0, 0);
      break;
    }
    shown = cur;
    shownN = curN;
    shownRate = rate;
    playAt = millis();
    if (conversationRunning || (rainUi && wideReady && cfg.rain >= 3)) cue.start(cur, curN, shownRate, playAt);
    if (!conversationRunning) layout(curText);
    doneChunks = i;
    int16_t *next = nullptr;
    size_t nextN = 0;
    uint32_t nextRate = rate;
    int nextTotal = total;
    nextText = "";
    dg.playChunksOk++;
    if (i + 1 < total) {
      bg([&] { next = fetch(i + 1, nextN, nextRate, nextTotal, err, nextText); });
      if (!next) {
        dg.playOk = 0;   // 次の区切りを取れず途切れる
        logErr("読み上げが途切れました: " + err);
      }
    }
    lastNetUse = millis();
    while (M5.Speaker.isPlaying() && !stop) pump();
    if (stop) M5.Speaker.stop();
    shown = nullptr;
    cue = {};
    if (conversationRunning && !stop)
      drawConversation(dg.playOk ? rain::St::Think : rain::St::Error, false, 0, 0);
    free(cur);
    cur = next;
    curN = nextN;
    rate = nextRate;
    total = nextTotal;
    curText = nextText;
  }
  if (cur) free(cur);
  M5.Speaker.end();
}

void speak(const net::Reply &r) {
  speakWith([&r](int i, size_t &n, uint32_t &rate, int &, String &err, String &text) { return net::speechChunk(cfg, r.turn, i, n, rate, text, err); }, r.chunks, r.rate, &r.text, true);
}

// 返事（話した・承認の答え・裏の結果。どれも同じ形）を受けたあとの共通の流れ。承認が要るなら「はい／いいえ」の画面
void handleReply(const net::Reply &r) {
  lastNetUse = millis();
  if (!r.ok) {
    connState = r.status == 401 || r.status == 403 ? 3 : (r.status > 0 ? 1 : 2);
    if (!conversationRunning && rainTalk()) companionHold(rain::St::Error, "うまくいきませんでした", C_ERR, r.error, 2800);   // 相棒が困る。続けて文字で理由を見せる
    addMsg("error", r.error);
    openMsg(msgCount - 1);
    wake();
    return;
  }
  connState = 1;
  if (r.said.length()) addMsg("user", r.said);
  addMsg("assistant", r.text);
  bgPending = r.state == "accepted";    // 裏で続く: 結果を 30 秒ごとに見に行く
  if (bgPending) st.unreadReady = false;
  if (r.state == "approval" && r.approvalId.length()) {
    apId = apNotified = r.approvalId;
    apText = r.approvalText.length() ? r.approvalText : r.text;
    mode = Mode::Approve;
  } else {
    apId = "";
    openMsg(msgCount - 1);
  }
  if (!conversationRunning) buzz(120);   // 返事が来た
  wake();
  if (!conversationRunning && rainTalk() && r.chunks == 0 && mode == Mode::Approve) companionHold(rain::St::Approve, "承認が要ります", C_WARN, "", 1600);
  if (!conversationRunning && !(rainTalk() && r.chunks > 0)) show();   // 相棒が読み上げるときは、読み終えてから文字の画面（loop の show）
  if (r.chunks > 0 && (!conversationRunning || conversationActive)) speak(r);
  else if (conversationRunning && conversationActive) {
    drawConversation(rain::St::Happy, false, 0, 0);
    const uint32_t began = millis();
    while (millis() - began < 330) {
      launcher::update();
      if (conversationStop()) break;
      delay(10);
    }
  }
  if (conversationRunning && mode == Mode::Approve) conversationActive = false;
  lastActive = millis();
}

bool conversationStop() {
  const auto t = touchNow();
  if (M5.BtnB.wasPressed() || M5.BtnPWR.wasClicked()
       || (t.wasClicked() && (wideReady ? board::landscape::stop.contains(t.x, t.y) :
                           (t.x >= 171 && t.x <= 295 && t.y >= 350 && t.y <= 445)))) {
    conversationActive = false;
  }
  return !conversationActive;
}

size_t listenConversation(int16_t *buf) {
  conversation::Vad vad;
  constexpr size_t preroll = 4 * MIC_CHUNK;
  size_t first = 0, used = 0;
  memset(buf, 0, preroll * sizeof(*buf));
  bool utterance = false;
  uint32_t lastDraw = 0, start = millis();
  M5.Speaker.end();
  micFailed = !M5.Mic.begin();
  if (micFailed) return 0;
  while (used + MIC_CHUNK <= MAX_REC_SAMPLES && millis() - start < 51000) {
    launcher::update();
    if (conversationStop()) break;
    int16_t *block = buf + (utterance ? used : first);
    if (!M5.Mic.record(block, MIC_CHUNK, MIC_RATE)) { micFailed = true; break; }
    const uint32_t queued = millis();
    while (M5.Mic.isRecording() && millis() - queued < 500) {
      launcher::update();
      if (conversationStop()) break;
      delay(3);
    }
    if (!conversationActive) break;
    if (M5.Mic.isRecording()) { micFailed = true; break; }
    const auto event = vad.observe(block, MIC_CHUNK);
    const float level = levelOf(block, MIC_CHUNK);
    if (event == conversation::Vad::Event::IdleTimeout) {
      conversationActive = false;
      break;
    }
    if (!utterance) {
      first = (first + MIC_CHUNK) % preroll;
      if (event == conversation::Vad::Event::Start) {
        // Rotate three already-detected voice blocks plus one block of context.
        std::rotate(buf, buf + first, buf + preroll);
        used = preroll;
        utterance = true;
      }
    } else {
      used += MIC_CHUNK;
      if (event == conversation::Vad::Event::End) break;
    }
    if (millis() - lastDraw >= 60) {
      drawConversation(utterance ? rain::St::Rec : rain::St::Idle, true, 0, level);
      lastDraw = millis();
    }
  }
  M5.Mic.end();
  return conversationActive && used >= MIC_RATE / 2 ? used : 0;
}

template <typename Held>
void talkTurn(Held held) {
  wake();
  setCpuFrequencyMhz(240);
  net::wifiBegin(cfg);   // しゃべっている間につなぐ
  int16_t *buf = (int16_t *)ps_malloc(MAX_REC_SAMPLES * sizeof(int16_t));
  if (!buf) {
    conversationActive = false;
    addMsg("error", "メモリが足りません");
    openMsg(msgCount - 1);
    return;
  }
  if (conversationRunning) drawConversation(rain::St::Idle, false, 0, 0);
  else if (rainTalk()) drawTalkScreen(rain::St::Rec, "聞いています", C_ACCENT, "話してください", 0, 0, 0);
  else drawBanner("聞いています", "話してください", C_ACCENT, 0);
  talkCancelled = false;
  size_t samples = conversationRunning ? listenConversation(buf) : record(buf, held);
  if (conversationRunning && samples == 0) {
    conversationActive = false;
    free(buf);
    return;
  }
  if (talkCancelled) {   // A+B になった（設定を開く操作）: 送らない。長押しは loop の settingsKey が続きを見る
    free(buf);
    show();
    return;
  }
  if (samples < MIC_RATE / 2) {
    free(buf);
    if (!micFailed && samples < MIC_RATE / 4) {   // 押してすぐ離した（0.25 秒未満）は押し間違いとして何も出さない
      show();
      return;
    }
    addMsg("error", micFailed ? "マイクを使えません（もう一度押してください）" : "録音が短すぎます。押したまま話してください");
    openMsg(msgCount - 1);
    return;
  }
  dg.recMs = samples * 1000 / MIC_RATE;
  {
    int peak = 0;
    for (size_t i = 0; i < samples; i += 4) peak = max(peak, (int)abs((int)buf[i]));
    dg.recPeak = peak;
  }
  // 送信と返事待ちは別のタスクで行い、待つあいだ相棒を動かす。機器からは「送っている」と「待っている」しか分からないので、
  // 最初の 1.5 秒を「聞き取り中」、その後を「考え中」とする（設計書 4.3 第 1 段）
  bool wifiOk = false;
  net::Reply r;
  auto work = [&] {
    wifiOk = net::wifiWait(15000);
    if (wifiOk) r = net::talk(cfg, (const uint8_t *)buf, samples * 2);
    free(buf);
  };
  if (rainTalk() || conversationRunning) {
    uint32_t t0 = millis(), last = 0;
    runBg(work, [&] {
      launcher::update();
      if (conversationRunning) conversationStop();
      if (millis() - last < 66) {
        delay(4);
        return;
      }
      last = millis();
      uint32_t el = millis() - t0;
      char sub[40];
      snprintf(sub, sizeof(sub), "%u 秒", (unsigned)(el / 1000));
      if (conversationRunning) drawConversation(!conversationActive ? rain::St::Idle : el < 1500 ? rain::St::Asr : rain::St::Think, false, 0, 0);
      else if (el < 1500) drawTalkScreen(rain::St::Asr, "聞き取っています", C_ACCENT, "", -1, 0, 0);
      else drawTalkScreen(rain::St::Think, "考えています…", C_THINK, sub, -1, 0, 0);
    });
  } else {
    drawBanner("考えています…", "聞き取って返事を作っています", C_WARN);
    work();
  }
  if (!wifiOk) {
    conversationActive = false;
    dg.wifiFail++;
    dg.recSent = 0;
    connState = 2;
    addMsg("error", "Wi-Fi につながりません。登録は設定（A+B 長押し）の「登録のしかた」で確かめられます");
    openMsg(msgCount - 1);
    return;
  }
  dg.recSent = r.ok ? 1 : 0;
  if (!r.ok) conversationActive = false;
  handleReply(r);
}

// ---------------------------------------------------------------- Noesis のニュースと知識の地図

void showError(const String &text) {
  addMsg("error", text);
  openMsg(msgCount - 1);
  wake();
}

void layoutNews() {
  const net::NewsItem &n = news[newsIndex];
  lines.clear();
  layoutMore(n.headline);
  newsTitleLines = lines.size();
  layoutMore(n.summary);
  page = 0;
}

void openNewsCard(int index) {
  newsIndex = constrain(index, 0, max(0, newsCount - 1));
  layoutNews();
  mode = Mode::News;
}

// 待ち受けで左へスワイプ。一覧は 5 分覚える（毎回 Noesis へ聞かない）
void openNews() {
  wake();
  if (!newsCount || millis() - newsAt > NEWS_KEEP_MS) {
    drawBanner("ニュースを取っています", "Noesis から読みます", C_ACCENT);
    if (!ensureNet(12000)) {
      connState = 2;
      showError("Wi-Fi につながりません");
      return;
    }
    String err;
    int n = net::news(cfg, news, MAX_NEWS, err);
    lastNetUse = millis();
    if (n <= 0) {
      showError(err.length() ? err : "ニュースを読めません");
      return;
    }
    newsCount = n;
    newsAt = millis();
    newsIndex = 0;
    connState = 1;
  }
  openNewsCard(newsIndex);
}

void speakNews() {
  int id = news[newsIndex].id;
  drawBanner("読み上げます", "要約を合成しています", C_ACCENT);
  if (!ensureNet(12000)) {
    showError("Wi-Fi につながりません");
    return;
  }
  speakWith([id](int i, size_t &n, uint32_t &rate, int &total, String &err, String &text) { return net::newsSpeech(cfg, id, i, n, rate, total, text, err); }, 0, net::SPEECH_RATE_DEFAULT, nullptr, true);
  lastActive = millis();
}

// 地図を取って出す（entity は id か名前。空は今日のニュースで目立つ物）。失敗したら今の画面のまま理由だけ出す
void openMap(const String &entity) {
  wake();
  drawBanner("地図を描いています", "Noesis の知識の地図", C_ACCENT);
  if (!ensureNet(12000)) {
    connState = 2;
    showError("Wi-Fi につながりません");
    return;
  }
  String err;
  size_t len = 0;
  long center = 0;
  uint8_t *png = net::kgmapPng(cfg, entity, len, center, err);
  lastNetUse = millis();
  if (!png) {
    showError(err.length() ? err : "地図を読めません");
    return;
  }
  connState = 1;
  freeMap();
  mapPng = png;
  mapLen = len;
  mapCenter = center;
  nbCount = 0;
  mode = Mode::Map;
}

// 地図をタップ: 隣の一覧
void openMapList() {
  if (!nbCount) {
    drawBanner("つながりを取っています", "", C_ACCENT);
    if (!ensureNet(12000)) {
      showError("Wi-Fi につながりません");
      return;
    }
    String err;
    nbCount = max(0, net::kgNeighbors(cfg, mapCenter, nbs, MAX_NB, nbCenterName, err));
    lastNetUse = millis();
    if (!nbCount) {
      showError(err.length() ? err : "つながる物はまだありません");
      mode = Mode::Map;
      return;
    }
  }
  nbPage = 0;
  mode = Mode::MapList;
}

// 承認の答え（画面のボタン）。返事は talk と同じ形なので、読み上げまで続ける
void decide(const char *decision) {
  String id = apId;
  drawBanner("送っています", decision[0] == 'y' ? "はい" : "いいえ", C_ACCENT);
  if (!ensureNet(12000)) {
    connState = 2;
    showError("Wi-Fi につながりません");
    return;
  }
  apId = "";
  st.approvalId = "";
  net::Reply r = net::approve(cfg, id, decision);
  handleReply(r);
}

// 待ち受けのタップ: 裏で終わった結果を読む
void fetchResult() {
  drawBanner("結果を取っています", "", C_ACCENT);
  if (!ensureNet(12000)) {
    connState = 2;
    showError("Wi-Fi につながりません");
    return;
  }
  st.unreadReady = false;
  readyNotified = false;
  handleReply(net::result(cfg));
}

// ---- 設定

void openMenu() {
  wake();
  freeMap();
  menuView = MenuView::List;
  menuPage = 0;
  mode = Mode::Menu;
}

void buildInfo() {
  drawBanner("つないでいます…", "情報を集めています", C_ACCENT);
  ensureNet(8000);
  char b[96];
  int up = millis() / 1000;
  infoRows[0] = String("版 ") + net::FIRMWARE;
  infoRows[1] = String("名前 ") + cfg.name;
  infoRows[2] = net::wifiUp() ? String("IP ") + WiFi.localIP().toString() : String("IP 未接続");
  snprintf(b, sizeof(b), "Wi-Fi %s %s", cfg.ssid.c_str(), net::wifiUp() ? (String(WiFi.RSSI()) + "dBm").c_str() : "");
  infoRows[3] = b;
  snprintf(b, sizeof(b), "電池 %d%% %.2fV%s", M5.Power.getBatteryLevel(), M5.Power.getBatteryVoltage() / 1000.0f, M5.Power.isCharging() ? " 充電中" : "");
  infoRows[4] = b;
  infoRows[5] = cfg.url;
  snprintf(b, sizeof(b), "稼働 %dh%02dm", up / 3600, up / 60 % 60);
  infoRows[6] = b;
  menuView = MenuView::Info;
}

void toast(const char *title, const char *sub, uint16_t color) {
  drawBanner(title, sub, color);
  delay(1600);
}

void menuSendDiag() {
  drawBanner("送っています", "診断", C_ACCENT);
  if (!ensureNet(12000)) {
    toast("つながりません", "Wi-Fi を確かめてください", C_ERR);
    return;
  }
  bool ok = net::postDiag(cfg, buildDiag());
  lastNetUse = millis();
  toast(ok ? "送りました" : "送れませんでした", "診断", ok ? C_OK : C_ERR);
}

void menuSendShot() {
  drawBanner("送っています", "画面の写し", C_ACCENT);
  if (!ensureNet(12000)) {
    toast("つながりません", "Wi-Fi を確かめてください", C_ERR);
    return;
  }
  bool ok = sendScreenshot();   // ControlDeck が頼んでいるときだけ受け取る（頼まれていないと 409）
  lastNetUse = millis();
  toast(ok ? "送りました" : "送れませんでした", ok ? "画面の写し" : "ControlDeck の画面で頼むと送れます", ok ? C_OK : C_WARN);
}

void cycleLevel(int item) {
  if (item == MI_BRIGHT) {
    cfg.bright = cfg.bright % 5 + 1;
    M5.Display.setBrightness(brightVal());
  } else if (item == MI_VOLUME) {
    int cur = 0;
    for (int k = 0; k < 5; k++)
      if (abs((int)cfg.volume - VOLUME_LV[k]) < abs((int)cfg.volume - VOLUME_LV[cur])) cur = k;
    cfg.volume = VOLUME_LV[(cur + 1) % 5];
    M5.Speaker.begin();
    M5.Speaker.setVolume(cfg.volume);
    M5.Speaker.tone(880, 120);    // 変えた音量で短く鳴らす
    delay(160);
    M5.Speaker.end();
  } else {
    int cur = 0;
    for (int k = 0; k < 5; k++)
      if (abs((int)cfg.dimSec - DIM_LV[k]) < abs((int)cfg.dimSec - DIM_LV[cur])) cur = k;
    cfg.dimSec = DIM_LV[(cur + 1) % 5];
    cfg.sleepSec = cfg.dimSec + 33;
  }
  store::save(cfg);
}

void openModels() {
  drawBanner("使える LLM を取っています", "", C_ACCENT);
  if (!ensureNet(12000)) {
    toast("Wi-Fi につながりません", "", C_ERR);
    return;
  }
  String err;
  llmCount = max(0, net::llmChoices(cfg, llms, MAX_LLM, llmCurrent, err));
  lastNetUse = millis();
  if (!llmCount) {
    toast("LLM の一覧を取れません", err.c_str(), C_ERR);
    return;
  }
  llmPage = 0;
  menuView = MenuView::Models;
}

void pickModel(int idx) {
  drawBanner("切り替えています", llms[idx].name.c_str(), C_ACCENT);
  String err;
  if (!ensureNet(12000) || !net::llmSelect(cfg, llms[idx].id, err)) {
    toast("切り替えられません", err.c_str(), C_ERR);
    return;
  }
  lastNetUse = millis();
  llmCurrent = llms[idx].id;
  st.modelShort = llms[idx].id.length() ? llms[idx].shortName : String();
  st.modelWhere = llms[idx].where;
  menuView = MenuView::List;
  toast("切り替えました", llms[idx].name.c_str(), C_OK);
}

void openVoices() {
  drawBanner("声の一覧を取っています", "", C_ACCENT);
  if (!ensureNet(12000)) {
    toast("Wi-Fi につながりません", "", C_ERR);
    return;
  }
  String err;
  voiceCount = max(0, net::voiceChoices(cfg, voices, MAX_VOICE, voiceCurrent, err));
  lastNetUse = millis();
  if (!voiceCount) {
    toast("声の一覧を取れません", err.c_str(), C_ERR);
    return;
  }
  voicePage = 0;
  menuView = MenuView::Voices;
}

// 声を選んだ: 試しの文を鳴らし、「これにする／戻る」の確認へ
void tryVoice(int idx) {
  voicePick = idx;
  drawBanner("試しに鳴らします", voices[idx].name.c_str(), C_ACCENT);
  if (!ensureNet(12000)) {
    toast("Wi-Fi につながりません", "", C_ERR);
    return;
  }
  net::VoiceChoice v = voices[idx];
  speakWith([&v](int, size_t &n, uint32_t &rate, int &, String &err, String &) { return net::voiceSample(cfg, v.id, n, rate, err); }, 1, net::SPEECH_RATE_DEFAULT);
  lastNetUse = millis();
  menuView = MenuView::Confirm;
}

void commitVoice() {
  if (voicePick < 0) return;
  drawBanner("切り替えています", voices[voicePick].name.c_str(), C_ACCENT);
  String err;
  if (!ensureNet(12000) || !net::voiceSelect(cfg, &voices[voicePick].id, -1, err)) {
    toast("切り替えられません", err.c_str(), C_ERR);
    menuView = MenuView::Voices;
    return;
  }
  lastNetUse = millis();
  voiceCurrent = voices[voicePick].id;
  st.voiceId = voiceCurrent;
  st.voiceName = voiceCurrent.length() ? voices[voicePick].name : String();
  menuView = MenuView::List;
  toast("切り替えました", voices[voicePick].name.c_str(), C_OK);
}

// 速さを 1 段進める（5 段で一巡）。サーバーへ保存する
void cycleSpeed() {
  int next = (voiceSpeedLevel() + 1) % 5;
  String err;
  if (!ensureNet(12000) || !net::voiceSelect(cfg, nullptr, net::VOICE_SPEEDS[next], err)) {
    toast("切り替えられません", err.c_str(), C_ERR);
    return;
  }
  lastNetUse = millis();
  st.voiceSpeed = net::VOICE_SPEEDS[next];
  char buf[24];
  snprintf(buf, sizeof(buf), "速さ %d/5", next + 1);
  toast("切り替えました", buf, C_OK);
}

void menuPick(int item) {
  switch (item) {
    case MI_CONVERSATION:
      if (cfg.ready()) { goIdle(); conversationActive = true; }
      else { freeMap(); mode = Mode::Setup; }
      break;
    case MI_LOOK: menuView = MenuView::Look; break;
    case MI_INFO: buildInfo(); break;
    case MI_BRIGHT: case MI_VOLUME: case MI_DIM: cycleLevel(item); break;
    case MI_LLM: openModels(); break;
    case MI_VOICE: openVoices(); break;
    case MI_SPEED: cycleSpeed(); break;
    case MI_DIAG: menuSendDiag(); break;
    case MI_SHOT: menuSendShot(); break;
    case MI_GUIDE: freeMap(); mode = Mode::Setup; break;   // 登録の案内（タップで戻る）
    case MI_HOME: backToHome(); break;
  }
}

bool menuInput(const m5::touch_detail_t &t) {
  if (M5.BtnA.isPressed() || M5.BtnB.isPressed()) return false;   // 入ったときの押しっぱなしを使わない
  bool flick = t.wasFlicked() || t.wasDragged();
  bool vertical = flick && abs(t.distanceY()) >= abs(t.distanceX()) && abs(t.distanceY()) > 40;
  if (menuView == MenuView::Confirm) {
    if (M5.BtnB.wasClicked()) menuView = MenuView::Voices;
    else if (t.wasClicked() && t.y >= 290 && t.y <= 380) {
      if (t.x < CX) menuView = MenuView::Voices;
      else commitVoice();
    } else return false;
    return true;
  }
  if (menuView == MenuView::Voices) {
    if (M5.BtnB.wasClicked() || (t.wasClicked() && t.y >= 372) || (vertical && t.distanceY() > 0 && voicePage == 0)) menuView = MenuView::List;
    else if (t.wasClicked()) {
      int r = (t.y - ROW_Y0) / ROW_H, idx = voicePage * MENU_ROWS + r;
      if (t.y >= ROW_Y0 && r < MENU_ROWS && idx < voiceCount) tryVoice(idx);
      else return false;
    } else if (vertical) {
      if (t.distanceY() < 0 && (voicePage + 1) * MENU_ROWS < voiceCount) voicePage++;
      else if (t.distanceY() > 0 && voicePage > 0) voicePage--;
    } else return false;
    return true;
  }
  if (menuView == MenuView::Models) {
    if (M5.BtnB.wasClicked() || (t.wasClicked() && t.y >= 372) || (vertical && t.distanceY() > 0 && llmPage == 0)) menuView = MenuView::List;
    else if (t.wasClicked()) {
      int r = (t.y - ROW_Y0) / ROW_H, idx = llmPage * MENU_ROWS + r;
      if (t.y >= ROW_Y0 && r < MENU_ROWS && idx < llmCount) pickModel(idx);
      else return false;
    } else if (vertical) {
      if (t.distanceY() < 0 && (llmPage + 1) * MENU_ROWS < llmCount) llmPage++;
      else if (t.distanceY() > 0 && llmPage > 0) llmPage--;
    } else return false;
    return true;
  }
  if (menuView == MenuView::Look) {
    if (M5.BtnB.wasClicked() || (t.wasClicked() && t.y >= 372) || (vertical && t.distanceY() > 0)) menuView = MenuView::List;
    else if (t.wasClicked() && t.y >= ROW_Y0 && t.y < ROW_Y0 + 2 * ROW_H) {
      if (t.y < ROW_Y0 + ROW_H) {
        cfg.rain = (cfg.rain + 5) % 6;  // くるり → もじゃまる → こむぎ → kizuna → レイン → なし → くるり
        if (cfg.rain) rain::select(cfg.rain);
      }
      else cfg.talkView = cfg.talkView ? 0 : 1;
      store::save(cfg);
      buzz(40);
    } else return false;
    return true;
  }
  if (menuView == MenuView::Info) {
    if (M5.BtnB.wasClicked() || t.wasClicked() || (vertical && t.distanceY() > 0)) menuView = MenuView::List;
    else return false;
    return true;
  }
  if (M5.BtnB.wasClicked() || (t.wasClicked() && t.y >= 372)) {
    goIdle();
  } else if (t.wasClicked()) {
    int r = (t.y - ROW_Y0) / ROW_H, idx = menuPage * MENU_ROWS + r;
    if (t.y >= ROW_Y0 && r < MENU_ROWS && idx < MENU_ITEMS) menuPick(idx);
    else return false;
  } else if (vertical) {
    if (t.distanceY() < 0 && (menuPage + 1) * MENU_ROWS < MENU_ITEMS) menuPage++;
    else if (t.distanceY() > 0 && menuPage > 0) menuPage--;
    else if (t.distanceY() > 0) goIdle();
  } else {
    return false;
  }
  return true;
}

// A を押した直後に B が来るかを短く待つ（来れば同時押し。来なければ今までどおり話す）
bool chordSoon(uint32_t ms) {
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    if (M5.BtnB.isPressed()) return true;
    if (!M5.BtnA.isPressed()) return false;
    delay(5);
    launcher::update();
  }
  return false;
}

// 待ち受け以外の見るだけの画面の操作。true なら何か変わった（再描画する）
bool browseInput(const m5::touch_detail_t &t) {
  bool flick = t.wasFlicked() || t.wasDragged();
  int dx = flick ? t.distanceX() : 0, dy = flick ? t.distanceY() : 0;
  bool horizontal = flick && abs(dx) > abs(dy) && abs(dx) > 60;
  bool vertical = flick && abs(dy) >= abs(dx) && abs(dy) > 40;
  if (mode == Mode::Approve) {
    if (t.wasClicked() && t.y >= 290 && t.y <= 380) decide(t.x >= CX ? "yes" : "no");    // 声の「はい／いいえ」も A ボタンで使える
    else if (M5.BtnB.wasClicked()) goIdle();     // 決めずに閉じる（承認待ちは待ち受けに残る）
    else return false;
    return true;
  }
  if (mode == Mode::News) {
    if (M5.BtnB.wasClicked()) {
      goIdle();
    } else if (t.wasClicked()) {
      speakNews();
    } else if (horizontal) {
      openNewsCard(newsIndex + (dx < 0 ? 1 : -1));    // 左へ: 次のニュース、右へ: 前
    } else if (vertical) {
      if (dy < 0 && page + 1 < pageCount()) page++;
      else if (dy > 0 && page > 0) page--;
      else if (dy > 0) goIdle();                       // 先頭で下へ: 閉じる
    } else {
      return false;
    }
    return true;
  }
  if (mode == Mode::Map) {
    if (M5.BtnB.wasClicked() || (vertical && dy > 0)) goIdle();
    else if (t.wasClicked()) openMapList();
    else return false;
    return true;
  }
  // MapList
  if (M5.BtnB.wasClicked() || (vertical && dy > 0 && nbPage == 0)) {
    mode = Mode::Map;
  } else if (t.wasClicked()) {
    int r = (t.y - ROW_Y0) / ROW_H, idx = nbPage * NB_ROWS + r;
    if (t.y < ROW_Y0) mode = Mode::Map;                      // 見出しをタップ: 地図へ戻る
    else if (r < NB_ROWS && idx < nbCount) openMap(String(nbs[idx].id));   // 選んだ物を中心に描き直す
    else return false;
  } else if (vertical) {
    int pages = max(1, (nbCount + NB_ROWS - 1) / NB_ROWS);
    if (dy < 0 && nbPage + 1 < pages) nbPage++;
    else if (dy > 0 && nbPage > 0) nbPage--;
  } else {
    return false;
  }
  return true;
}

// ---------------------------------------------------------------- 試しの命令（USB シリアル。実機の試験はこれで回す）
//   ver / perf / t ui / t shot / t key a|b|ab [ms] / t tap x y / t rawtap x y / t menu / t idle / t guide / t wake / t status / t news / t map / t back

const char *modeName() {
  return mode == Mode::Idle ? "idle" : mode == Mode::Reader ? "reader" : mode == Mode::News ? "news" : mode == Mode::Map ? "map" : mode == Mode::MapList ? "maplist" : mode == Mode::Approve ? "approve" : mode == Mode::Menu ? "menu" : "setup";
}

// いま送ってある面（cv）を USB へ送る。M5BootLoader の tools/shot2png.py <記録> <png> で絵にする
void shotOut() {
  auto *visible = frameLayout.last(cv, wide);
  const uint8_t *px = visible ? (const uint8_t *)visible->getBuffer() : nullptr;
  const int w = visible ? visible->width() : 0, h = visible ? visible->height() : 0;
  if (!px || w < 1 || h < 1) {
    Serial.println("T SHOT ERR nobuf");
    return;
  }
  static const char tb[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const size_t total = (size_t)w * h * 2, step = 192;   // 3 の倍数（行ごとに独立した base64）
  Serial.printf("T SHOT %d %d\n", w, h);
  char line[2 + 256 + 2];
  for (size_t off = 0; off < total; off += step) {
    const size_t n = min(step, total - off);
    size_t o = 0;
    line[o++] = 'S';
    line[o++] = ' ';
    for (size_t i = 0; i < n; i += 3) {
      const uint32_t b0 = px[off + i], b1 = i + 1 < n ? px[off + i + 1] : 0, b2 = i + 2 < n ? px[off + i + 2] : 0;
      const uint32_t v = b0 << 16 | b1 << 8 | b2;
      line[o++] = tb[v >> 18];
      line[o++] = tb[(v >> 12) & 63];
      line[o++] = i + 1 < n ? tb[(v >> 6) & 63] : '=';
      line[o++] = i + 2 < n ? tb[v & 63] : '=';
    }
    line[o++] = '\n';
    Serial.write((const uint8_t *)line, o);
  }
  Serial.println("T SHOT END");
}

void testLine(char *ln) {
  char a[12] = "", b[12] = "";
  int x = 0, y = 0;
  if (!strcmp(ln, "ver")) {
    Serial.printf("companion %s ready=%d\n", net::FIRMWARE, cfg.ready());
  } else if (!strcmp(ln, "perf")) {
    Serial.printf("PERF internal=%u min=%u largest=%u psram=%u loop_stack_free=%u bg_stack_min=%d frames=%u frame_ms=%.1f max_ms=%u\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)ESP.getFreePsram(),
                  (unsigned)uxTaskGetStackHighWaterMark(nullptr), bgStackMin == 0xFFFFFFFFu ? -1 : (int)bgStackMin,
                  (unsigned)ui.frames, ui.frames ? (float)ui.totalMs / ui.frames : 0.0f, (unsigned)ui.maxMs);
  } else if (!strcmp(ln, "perf reset")) {   // 描画の時間の集計を 0 から（相棒ごとに比べる用）
    ui = UiStat();
    Serial.println("PERF reset");
  } else if (sscanf(ln, "t buddy %d", &x) == 1 && x >= 0 && x <= 5) {   // 相棒を直に替える（設定に保存しない。試し用）
    cfg.rain = (uint8_t)x;
    if (cfg.rain) rain::select(cfg.rain);
    ui = UiStat();
    Serial.printf("T OK buddy %d\n", x);
  } else if (!strcmp(ln, "t ui")) {
    static const char *mv[] = {"list", "info", "confirm", "models", "voices", "look"};
    Serial.printf("T UI mode=%s menu=%s page=%d screen=%s dim=%d ready=%d conn=%d msgs=%d buddy=%d\n", modeName(),
                  mode == Mode::Menu ? mv[(int)menuView] : "-", mode == Mode::Menu ? menuPage : page, screenOn ? "on" : "off", dimmed, cfg.ready(), connState, msgCount, cfg.rain);
  } else if (!strcmp(ln, "t shot")) {
    shotOut();
  } else if (sscanf(ln, "t key %11s %d", a, &x) >= 1) {
    const uint8_t mask = !strcmp(a, "a") ? 1 : !strcmp(a, "b") ? 2 : !strcmp(a, "ab") ? 3 : !strcmp(a, "pwr") ? 4 : 0;
    if (mask) launcher::vkeyPress(mask, x > 0 ? x : 200);
    Serial.printf(mask ? "T OK key %s\n" : "T ERR key %s\n", a);
  } else if (sscanf(ln, "t %11s %d %d", b, &x, &y) == 3 && (!strcmp(b, "tap") || !strcmp(b, "rawtap"))) {
    if (!strcmp(b, "rawtap")) {
      launcher::touchFix(x, y);
      if (wideReady && conversationRunning) {
        if (!board::Rect{0, 0, board::landscape::width, board::landscape::height}.contains(x, y)) return;
      } else if (wideWorkspace()) {
        using namespace board::landscape;
        if (sidePanel.contains(x, y)) x += auxiliaryOffset;
        else {
          const auto pane = board::fit(height, height);
          if (!pane.contains(x,y)) return;
          x = pane.logicalX(x);
          y = pane.logicalY(y);
        }
      } else {
        if (!viewport.contains(x, y)) return;
        x = viewport.logicalX(x);
        y = viewport.logicalY(y);
      }
    }
    launcher::vtap(x, y);
    Serial.printf("T OK tap %d %d\n", x, y);
  } else if (!strcmp(ln, "t menu")) {
    openMenu();
    show();
    Serial.println("T OK menu");
  } else if (!strcmp(ln, "t idle")) {
    wake();
    goIdle();
    show();
    Serial.printf("T OK %s\n", modeName());
  } else if (!strcmp(ln, "t guide")) {
    wake();
    freeMap();
    mode = Mode::Setup;
    show();
    Serial.println("T OK guide");
  } else if (!strcmp(ln, "t wake")) {
    wake();
    show();
    Serial.println("T OK wake");
  } else if (!strcmp(ln, "t status")) {
    refreshStatus(true);
    show();
    Serial.printf("T OK status conn=%d reason=%d\n", connState, net::wifiLastReason());
  } else if (!strcmp(ln, "t news") || !strcmp(ln, "t map")) {
    if (!cfg.ready()) {
      Serial.println("T ERR not registered");
      return;
    }
    if (ln[2] == 'n') openNews();
    else openMap("");
    show();
    Serial.printf("T OK %s\n", modeName());
  } else if (!strcmp(ln, "t back")) {
    Serial.println("T OK back");
    Serial.flush();
    backToHome();
  } else if (ln[0]) {
    Serial.printf("T ERR unknown: %s\n", ln);
  }
}

void testPoll() {
  static char ln[64];
  static size_t n = 0;
  while (Serial.available()) {
    const int c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      ln[n] = 0;
      n = 0;
      testLine(ln);
    } else if (n + 1 < sizeof(ln)) {
      ln[n++] = (char)c;
    }
  }
}

}  // namespace

// PSRAM の読み書きの自己試験（arduino-esp32 #12480: 古い土台では 32KB のキャッシュを超えると
// オクタル PSRAM の読み出しが壊れる報告。Wi-Fi・lwIP の作業領域も PSRAM に置かれる）。起動時に 1 回、
// 256KB に模様を書いて読み戻し、合わない語の数を診断の mem.psram_bad に出す（0 が正常）。
void psramSelfTest() {
  const size_t n = 256 * 1024 / 4;
  uint32_t *p = (uint32_t *)ps_malloc(n * 4);
  if (!p) return;
  for (size_t i = 0; i < n; i++) p[i] = (uint32_t)(i * 2654435761u) ^ 0xA5A55A5Au;
  int32_t bad = 0;
  for (size_t i = 0; i < n; i++)
    if (p[i] != ((uint32_t)(i * 2654435761u) ^ 0xA5A55A5Au)) bad++;
  free(p);
  psramBad = bad;
}

void setup() {
  launcher::begin("companion", FW_VERSION);   // 最初に名乗る（OS の台帳）
  Serial.begin(115200);
  auto c = M5.config();
  c.internal_mic = true;
  c.internal_spk = true;
  c.output_power = false;
  M5.begin(c);
  // 電源の緑のライトを消す（利用者 2026-12-05「電源の緑のライト消せるか」）。M5Unified は StopWatch の起動で
  // M5PM1 の LED_EN を入れる（Power_Class.inl）。充電の表示が別の部品で直に光る場合はここでは消えない。
  if (!board::coreS3) M5.Power.M5pm1.setLedEnLevel(false);
  store::load(cfg);
  M5.Display.setBrightness(brightVal());
  cv.setColorDepth(16);
  cv.setPsram(true);
  if (!cv.createSprite(W, W)) {
    Serial.println("[companion] display framebuffer unavailable");
    launcher::back();
    return;
  }
  M5.Display.fillScreen(0);
  cv.setPivot(CX, CY);
  if (board::coreS3 && M5.Display.width() == board::landscape::height &&
      M5.Display.height() == board::landscape::width) M5.Display.setRotation(1);
  viewport = board::fit(M5.Display.width(), M5.Display.height());
  if (board::coreS3 && board::landscape::supported(M5.Display.width(), M5.Display.height())) {
    wide.setColorDepth(16);
    wide.setPsram(true);
    wideReady = wide.createSprite(board::landscape::width, board::landscape::height) != nullptr;
  }
  psramSelfTest();
  if (!rain::begin()) logErr("相棒の絵を読めません（文字の画面になります）");
  readCoredump();
  restoreClockFromRtc();
  rain::select(cfg.rain);
  lastActive = millis();
  Serial.printf("[companion] %s board=%s display=%dx%d ready=%d\n", net::FIRMWARE, board::id,
                M5.Display.width(), M5.Display.height(), cfg.ready());
  if (!cfg.ready()) {   // OS の登録がまだ: 案内を出す（Wi-Fi の入口は持たない）
    mode = Mode::Setup;
    show();
    return;
  }
  drawBanner("つないでいます…", cfg.name.c_str(), C_ACCENT);
  refreshStatus(true);
  show();
  if (shotPending) {
    shotPending = false;
    sendScreenshot();
  }
}

void loop() {
  launcher::update();   // M5.update() の代わり（USB の試しの仮想のボタンを入れる）
  testPoll();
  if (conversationActive) {
    conversationRunning = true;
    talkTurn([] { return false; });
    conversationRunning = false;
    // An actionable approval must land in its existing explicit UI, never be auto-approved.
    if (!conversationActive) {
      if (mode != Mode::Approve) goIdle();
      show();
    }
    return;
  }
  auto t = touchNow();
  bool anyInput = M5.BtnA.isPressed() || M5.BtnB.isPressed() || t.isPressed() || t.wasClicked();

  if (anyInput) {
    bool wasOff = !screenOn;
    wake();
    if (wasOff) {
      // 画面の写しの頼みは status でしか分からない。画面が消えている時間が長いと 5 分の定期の更新は起きないので、
      // 起こしたときは 60 秒以上空いていれば取り直す（0.5.2。それまでは 5 分空かないと頼みを見に行かなかった）
      refreshStatus(lastStatusAt != 0 && millis() - lastStatusAt >= 60000);
      show();
      if (shotPending) {
        shotPending = false;
        sendScreenshot();
      }
      return;   // 起こした入力は使わない（ボタンが話し始めなど意図しない動作にならないように）
    }
  }

  // 設定: A と B を同時に 0.8 秒（どの画面からでも。開いていれば閉じる）。判定は shim（全アプリ共通）
  if (launcher::settingsKey()) {
    buzz(80);
    if (mode == Mode::Menu) goIdle();
    else openMenu();
    show();
    return;
  }
  if (launcher::settingsKeysHeld()) {   // 2 つのキーを押している間は、単独のキーの操作（話し始め・戻る）を動かさない
    delay(10);
    return;
  }

  if (wideWorkspace() && (t.state != m5::touch_state_t::none) &&
      (t.x >= board::landscape::auxiliaryOffset ||
                          t.base_x >= board::landscape::auxiliaryOffset)) {
    using namespace board::landscape;
    if (t.wasClicked() && t.base_x >= auxiliaryOffset && t.x >= auxiliaryOffset) {
      const int x = t.x - auxiliaryOffset, base = t.base_x - auxiliaryOffset;
      if (sidePrimary.contains(x, t.y) && sidePrimary.contains(base, t.base_y)) {
        if (mode == Mode::Menu) goIdle();
        else openMenu();
        show();
      } else if (sideSecondary.contains(x, t.y) && sideSecondary.contains(base, t.base_y)) {
        backToHome();
      }
    }
    powerTick();
    delay(10);
    return;
  }

  if (mode == Mode::Setup) {   // 登録の案内
    if (M5.BtnB.wasClicked() || t.wasClicked()) {
      if (!cfg.ready()) backToHome();   // 登録は OS のホームで
      goIdle();
      show();
    } else if (screenOn && millis() - lastDraw > 5000) {
      show();
    }
    powerTick();
    delay(screenOn ? 10 : 30);
    return;
  }

  // 未登録の間は話せない（設定から別の画面にいても、話そうとしたら登録の案内へ）
  if (!cfg.ready() && (M5.BtnA.wasPressed() || t.wasHold())) {
    freeMap();
    mode = Mode::Setup;
    show();
    return;
  }

  // A を押した瞬間に B も押されていれば（または 150ms 以内に B が来れば）同時押し＝設定の長押しの始まり。話し始めにしない
  if (M5.BtnA.wasPressed()) {
    if (M5.BtnB.isPressed() || chordSoon(150)) return;
    if (M5.BtnA.isPressed()) talkRequestedByButton = true;   // 待っているあいだに押し始めを使い切ったので、ここで話し始めにする
    else return;                                              // 一瞬だけ押して離した（話し始めにしない）
  }

  // 押して話す: A ボタン、または画面の長押し（押している間。離すと送る）
  if (M5.BtnA.wasPressed() || talkRequestedByButton) {
    talkRequestedByButton = false;
    // 話している途中で B も押されたら（A+B＝設定を開く操作）、録音をやめて送らない
    talkTurn([] {
      launcher::update();
      if (M5.BtnB.isPressed()) {
        talkCancelled = true;
        return false;
      }
      return M5.BtnA.isPressed();
    });
    show();
    return;
  }
  if (t.wasHold()) {
    talkTurn([] { launcher::update(); return touchNow().isPressed(); });
    show();
    return;
  }

  if (mode == Mode::Idle) {
    if (cfg.ready() && (t.wasFlicked() || t.wasDragged()) && abs(t.distanceX()) > 60 && abs(t.distanceX()) > abs(t.distanceY())) {
      if (t.distanceX() < 0) openNews();      // 左へスワイプ: ニュース
      else openMap("");                        // 右へスワイプ: 知識の地図
      show();
    } else if (t.wasClicked() && st.ok && apId.length()) {
      mode = Mode::Approve;      // 承認待ちを開く
      show();
    } else if (t.wasClicked() && st.ok && st.unreadReady) {
      fetchResult();
      show();
    } else if (t.wasClicked() && msgCount > 0) {
      openMsg(msgCount - 1);
      show();
    } else if (M5.BtnB.wasClicked() && msgCount > 0) {
      openMsg(msgCount - 1);
      show();
    } else if (screenOn && (millis() - lastDraw > 20000)) {
      show();   // 時刻を進める（暗いあいだは 20 秒ごと）
    } else if (screenOn && !dimmed && rainOn() && millis() - lastDraw > 250) {
      show();   // 相棒を動かす（明るいあいだだけ 4 コマ/秒。暗くなったら止める）
    } else if (screenOn && !dimmed && millis() - lastDraw > 5000) {
      show();
    }
  } else if (mode == Mode::Menu) {
    if (menuInput(t)) show();
    if (millis() - lastActive > 60000) {    // 60 秒操作が無ければ待ち受けへ
      goIdle();
      show();
    }
  } else if (mode == Mode::News || mode == Mode::Map || mode == Mode::MapList || mode == Mode::Approve) {
    if (browseInput(t)) show();
    if (mode != Mode::Approve && millis() - lastActive > BROWSE_IDLE_MS) {   // 見終わったら待ち受けへ
      goIdle();
      show();
    }
  } else if (mode == Mode::Reader) {
    bool changed = false;
    if (M5.BtnB.wasClicked() || t.wasClicked()) {
      if (page + 1 < pageCount()) page++;
      else goIdle();
      changed = true;
    } else if (t.wasFlicked() || t.wasDragged()) {
      int dx = t.distanceX(), dy = t.distanceY();
      if (abs(dy) >= abs(dx) && abs(dy) > 40) {
        if (dy < 0 && page + 1 < pageCount()) page++;
        else if (dy > 0 && page > 0) page--;
        changed = true;
      } else if (abs(dx) > 60) {
        openMsg(dx > 0 ? msgIndex - 1 : msgIndex + 1);   // 右へ: 前の発言、左へ: 次の発言
        changed = true;
      }
    }
    if (changed) show();
    if (millis() - lastActive > 25000) {   // 見終わったら待ち受けへ
      goIdle();
      show();
    }
  }

  // 状態の取得（status と、そのついでの diag・画面の写しの依頼・更新の知らせ）は、画面が点いて待ち受けにいるあいだ 5 分ごとに行う。
  // 起こしたときと起動時だけだと、使い続けているあいだ（画面が消えない）と、起動時の失敗の後に、永久に呼ばれない（0.5.0 の実機）。
  // 失敗や見送りでも 30 秒は空ける
  if (mode == Mode::Idle && screenOn && cfg.ready() && !anyInput && millis() > nextStatusTry &&
      (lastStatusAt == 0 || millis() - lastStatusAt >= STATUS_EVERY_MS)) {
    nextStatusTry = millis() + 30000;
    refreshStatus();
    if (shotPending) {
      shotPending = false;
      sendScreenshot();
    }
    show();
  }

  // 裏の結果を待つあいだは 30 秒ごとに知らせの有無だけ見る（待ちが無ければ今の 5 分のまま）
  if (bgPending && millis() - lastStatusAt > STATUS_WAIT_MS) refreshStatus(true, true);
  static bool launcherOk = false;
  if (!launcherOk && millis() > 30000) {   // 30 秒落ちずに動いた
    launcher::confirm();
    launcherOk = true;
  }
  powerTick();
  delay(screenOn ? 10 : 30);
}
