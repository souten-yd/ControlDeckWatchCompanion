// アプリの入れ方。ota 区画を指定して書く: Arduino の Update は「次の面」を選べないので esp_ota_* を直に使う。
// 手順: 大きさの確認 → 区画へ書きながら sha256 を数える → 一致したときだけ end。起動先（台帳の A_<id>）は呼び出し側が選んだときだけ変える。
// 失敗・電源断で壊れた途中の画像を起動しないよう、失敗したら先頭の 4KB を消して画像として無効にする（呼び出し側は台帳の面も消す）。
#pragma once
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClient.h>
#ifndef LAUNCHER_NO_TLS
#include <WiFiClientSecure.h>
#endif
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <mbedtls/sha256.h>

namespace installer {

inline String hex(const uint8_t *h) {
  static const char *d = "0123456789abcdef";
  String s;
  for (int i = 0; i < 32; i++) {
    s += d[h[i] >> 4];
    s += d[h[i] & 15];
  }
  return s;
}

// 面の先頭を消して「画像ではない」状態にする（削除・失敗の後始末）
inline void invalidate(const esp_partition_t *part) {
  if (part) esp_partition_erase_range(part, 0, 4096);
}

// url の bin を part へ書く。size・sha256 が一致しなければ失敗。成功なら空の文字列、失敗は理由。
inline String install(const String &url, const String &bearer, const esp_partition_t *part, size_t size, const String &wantSha,
                      void (*progress)(float) = nullptr) {
  if (!part || size < 65536 || size > part->size) return "大きさが合いません";
  WiFiClient plain;
#ifndef LAUNCHER_NO_TLS
  WiFiClientSecure secure;
#endif
  HTTPClient http;
  bool ok;
#ifndef LAUNCHER_NO_TLS
  if (url.startsWith("https://")) {
    secure.setInsecure();
    ok = http.begin(secure, url);
  } else
#endif
  {
    ok = !url.startsWith("https://") && http.begin(plain, url);
  }
  if (!ok) return "住所が正しくありません";
  http.setTimeout(15000);
  if (bearer.length()) http.addHeader("Authorization", String("Bearer ") + bearer);
  int code = http.GET();
  if (code != 200) {
    http.end();
    return String("取得に失敗 ") + code;
  }
  int len = http.getSize();
  if (len <= 0 || (size_t)len != size) {   // Content-Length が無い（チャンク）と区切りが混ざって sha256 が合わなくなる
    http.end();
    return len <= 0 ? "応答に Content-Length がありません" : "目録の大きさと違います";
  }
  esp_ota_handle_t h;
  if (esp_ota_begin(part, size, &h) != ESP_OK) {
    http.end();
    invalidate(part);
    return "書き込み先を開けません";
  }
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  static uint8_t buf[4096];
  size_t done = 0;
  WiFiClient *s = http.getStreamPtr();
  uint32_t last = millis();
  String err;
  while (done < size && err.isEmpty()) {
    size_t want = min(sizeof(buf), size - done);
    int n = s->available() > 0 ? s->readBytes(buf, min((size_t)s->available(), want)) : 0;
    if (n <= 0) {
      if (!s->connected() && s->available() <= 0) err = "受信が途中で切れました";
      else if (millis() - last > 15000) err = "受信が止まりました";
      else delay(2);
      continue;
    }
    last = millis();
    mbedtls_sha256_update(&sha, buf, n);
    if (esp_ota_write(h, buf, n) != ESP_OK) err = "書き込みに失敗";
    done += n;
    if (progress) progress((float)done / size);
  }
  uint8_t digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  http.end();
  if (err.isEmpty() && hex(digest) != wantSha) err = "sha256 が合いません（破棄しました）";
  if (!err.isEmpty()) {
    esp_ota_abort(h);
    invalidate(part);
    return err;
  }
  if (esp_ota_end(h) != ESP_OK) {   // 先頭の 0xE9・各部の検査。起動先は変えない
    invalidate(part);
    return "画像の検査に失敗";
  }
  return "";
}

}  // namespace installer
