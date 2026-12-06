// Wi-Fi の切れた理由の言葉（0.5.6）。Arduino に依らない（tools/host/test_wifi.cpp で試験する）。
// reason 15（4WAY_HANDSHAKE_TIMEOUT）は「パスワード違い」と決めつけない: 鍵の交換の時間切れは、
// 同じ名前の別の Wi-Fi（近所の初期名の機器・中継器）へつないだとき・電波が弱いときにも出る
// （2026-12-06 の StopWatch: 前日につながっていたのと同じパスワードのまま 15 が続いた）。
// つながらなかった後に 1 回だけ周りを調べた結果（WifiSurvey）があれば、それで言葉を選ぶ。
#pragma once

namespace wifireason {

struct Survey {
  int same = -1;     // 同じ名前の AP の数（-1 は未調査）
  int bestRssi = 0;  // そのうち最も強い電波（dBm）
  int bestCh = 0;
  int auth = -1;     // wifi_auth_mode_t（最も強い AP）
};

constexpr int kWeakRssi = -80;   // これより弱いと鍵の交換が落ちやすい

// 画面の 2 行目の短い理由。空は「出さない」。末尾が空白なら呼び出し側で番号を足す
inline const char *ja(int r, const Survey &s) {
  switch (r) {
    case 0: case 8: return "";   // 8 は自分で切ったとき
    case 201: return "Wi-Fi が見つからない";
    case 200: return "電波が弱い";
    case 203: case 5: return "接続を断られた";
    case 205: return "接続に失敗";
    case 2: case 15: case 202: case 204:
      if (s.same == 0) return "Wi-Fi が見つからない";
      if (s.same >= 2) return "同じ名前の Wi-Fi が複数";
      if (s.same == 1 && s.bestRssi < kWeakRssi) return "電波が弱い";
      return r == 202 ? "パスワード違い" : "パスワード違いか電波";
    default: return "切れた理由 ";
  }
}

}  // namespace wifireason
