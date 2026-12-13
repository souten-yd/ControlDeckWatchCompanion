// Wi-Fi の接続先（プライマリ 0・予備 1）の替え方（Arduino に依らない。tools/host/test_wifi.cpp で試験する）。
// コンパニオンは話している間に裏でつなぐので、shim（launcher_wifi.h）のようにスキャンで順を決めて待つことはしない。
// 前につながった方を覚え（電源が入っている間だけ）、つながらなかったら次の試しでもう一方へ替える。
#pragma once

namespace wifipick {
// つながらなかった後に試す接続先。予備が無ければ常にプライマリ
inline int next(bool hasSecondary, int cur) { return hasSecondary ? (cur ? 0 : 1) : 0; }
}  // namespace wifipick
