// ControlDeck の機器側 API（/api/v1/companion/device/*）を呼ぶ。Wi-Fi は必要なときだけ入れる。
#pragma once
#include <Arduino.h>
#include "wifi_reason.h"
#include <ArduinoJson.h>
#include "store.h"

namespace net {
#ifndef FW_VERSION
#define FW_VERSION "0.0.0"
#endif
constexpr const char *FIRMWARE = FW_VERSION;
constexpr uint32_t SPEECH_RATE_DEFAULT = 24000;

struct Reply {
  bool ok = false;
  int status = 0;
  String error;       // 画面に出す理由（サーバーの detail か通信の失敗）
  String said, text;  // 聞き取った文・返事
  String turn;
  int chunks = 0;
  uint32_t rate = SPEECH_RATE_DEFAULT;
  String state;                 // "done" / "accepted"（裏で続ける）/ "approval"（承認待ち）
  String approvalId, approvalText;
};

struct FwOffer {
  bool available = false;
  String version, sha256;
  size_t size = 0;
  bool force = false;   // ControlDeck の画面で「更新する」が押された
};

struct Status {
  bool ok = false;
  int status = 0;
  String error;
  uint32_t now = 0;
  int utcOffsetMin = 0;
  int attention = 0;
  String top, lastReply;
  int jobs = 0;
  bool speech = false;
  FwOffer fw;
  bool shotRequested = false;   // 画面の写しを頼まれている
  bool unreadReady = false;     // 裏で終わった結果がある（POST /result で取り出す）
  bool unreadPending = false;   // 裏の仕事がまだ続いている
  String approvalId, approvalText;   // 承認待ち（無ければ空）
  String modelShort, modelWhere;     // 今の使う LLM の短い名前と local/cloud（待ち受けに小さく出す）
  String voiceId, voiceName;         // 今の読み上げの声（id 空は既定）
  float voiceSpeed = 0;              // 読み上げの速さ（0 は既定）
};

// 使う LLM（ControlDeck の GET /device/models）。where は "local" か "cloud"。id が空は既定（手元の自動）
struct LlmChoice {
  String id, name, shortName, where;
};

// 読み上げの声（ControlDeck の GET /device/voices）。id が空は既定（ControlDeck 全体の設定の声）
struct VoiceChoice {
  String id, name;
};
// 速さの 5 段（サーバーの companion/voice.SPEED_STEPS と同じ。3 番目が全体の既定 1.05）
constexpr float VOICE_SPEEDS[5] = {0.85f, 0.95f, 1.05f, 1.25f, 1.5f};

struct Message {
  String role, text;
};

// Noesis のニュース（ControlDeck の GET /device/news）と知識の地図（GET /device/kgmap。PNG）
struct NewsItem {
  int id = 0;
  String headline, source, when, summary;
};
struct Neighbor {
  long id = 0;
  String name, rel;
};

void wifiBegin(const Settings &s);          // つなぎ始める（待たない）
bool wifiWait(uint32_t timeoutMs);          // つながるまで待つ
bool wifiUp();
void wifiOff();
int wifiLastReason();                        // 最後に切れた理由（wifi_err_reason_t。0 は無し）
const char *wifiReasonJa(int reason);       // 画面用の短い理由（日本語。周りを調べた結果で選ぶ）
void scanAllChannels();                      // 次の WiFi.begin を「全チャンネルを調べて最も強い同名の AP へ」にする（0.5.6）
void wifiSurveyNow(const String &ssid);      // つながらなかった後に周りを 1 回調べる（同名の AP の数・強さ。5 分に 1 回まで）
const wifireason::Survey &wifiSurvey();      // 最後に調べた結果（same = -1 は未調査）

bool pair(const Settings &s, const String &code, String &keyOut, String &error);
Reply talk(const Settings &s, const uint8_t *pcm, size_t bytes);
Status status(const Settings &s);
// 承認の答え（decision は "yes" / "no"）と、裏で終わった結果の取り出し。返事は talk と同じ形
Reply approve(const Settings &s, const String &id, const char *decision);
Reply result(const Settings &s);
int history(const Settings &s, Message *out, int maxCount);
// 診断（JSON）と画面の写し（PNG）を送る。どちらも状態の更新と同じ起床・同じ接続のついでに呼ぶ
bool postDiag(const Settings &s, const String &json);
int postScreenshot(const Settings &s, const uint8_t *png, size_t bytes);
// ファームウェアを落として ota の空き面へ書く。sha256 が合ったときだけ切り替える（合わなければ破棄して false）。
// progress(0..1) を呼ぶ。切り替えたら true（呼び出し側が再起動する）。
bool downloadFirmware(const Settings &s, const FwOffer &offer, void (*progress)(float), String &error);
// 使える LLM の一覧と今の選択（currentId）。件数（失敗は -1 で error に理由）。選択は PUT（id 空で既定へ戻す）
int llmChoices(const Settings &s, LlmChoice *out, int maxCount, String &currentId, String &error);
bool llmSelect(const Settings &s, const String &id, String &error);
// 読み上げの声の一覧と今の選択。件数（失敗は -1 で error に理由）。選択は PUT（声か速さの片方だけでもよい。速さ <0 は変えない）
int voiceChoices(const Settings &s, VoiceChoice *out, int maxCount, String &currentId, String &error);
bool voiceSelect(const Settings &s, const String *id, float speed, String &error);
// 試しの文を、その声（id 空は既定）で合成して返す（保存しない。速さは今の選択）。呼び出し側が free する
int16_t *voiceSample(const Settings &s, const String &id, size_t &samples, uint32_t &rate, String &error);
// ニュースの一覧。件数を返す（失敗は -1 で error に理由）。理由は ControlDeck の detail（Noesis に届かない等）
int news(const Settings &s, NewsItem *out, int maxCount, String &error);
// ニュースの要約の読み上げ（n 番目の区切り）。chunks に区切りの総数、text にその区切りの字幕（X-Chunk-Text を復号。古いサーバーは空）が入る。呼び出し側が free する
int16_t *newsSpeech(const Settings &s, int articleId, int index, size_t &samples, uint32_t &rate, int &chunks, String &text, String &error);
// 知識の地図の PNG を PSRAM に取る（entity は id か名前。空は今日目立つ物）。呼び出し側が free する。centerId に中心の id
uint8_t *kgmapPng(const Settings &s, const String &entity, size_t &len, long &centerId, String &error);
// 地図に出ている隣の一覧。件数（失敗は -1）。centerName に中心の名前
int kgNeighbors(const Settings &s, long centerId, Neighbor *out, int maxCount, String &centerName, String &error);
// 読み上げの区切りを PSRAM に取る（呼び出し側が free する）。成功なら samples を返す。text は字幕（上と同じ）
int16_t *speechChunk(const Settings &s, const String &turn, int index, size_t &samples, uint32_t &rate, String &text, String &error);
}  // namespace net
