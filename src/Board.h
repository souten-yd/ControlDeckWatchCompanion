#pragma once

// Shared 466×466 UI, mapped without cropping onto the physical panel.
namespace board {
constexpr int logicalSize = 466;
#if defined(BOARD_CORES3)
constexpr bool coreS3 = true;
constexpr char id[] = "cores3";
constexpr char settingsLabel[] = "電源の短押しで設定";
constexpr char setupLabel[] = "電源の短押し → 登録のしかた";
#else
constexpr bool coreS3 = false;
constexpr char id[] = "stopwatch";
constexpr char settingsLabel[] = "A+B 長押しで設定";
constexpr char setupLabel[] = "A+B 長押し → 登録のしかた";
#endif

struct Viewport {
  int side, left, top;
  constexpr bool contains(int x, int y) const {
    return x >= left && x < left + side && y >= top && y < top + side;
  }
  constexpr int logicalX(int x) const { return (x - left) * logicalSize / side; }
  constexpr int logicalY(int y) const { return (y - top) * logicalSize / side; }
  constexpr float zoom() const { return static_cast<float>(side) / logicalSize; }
};
constexpr Viewport fit(int w, int h) {
  const int side = w < h ? w : h;
  return {side, (w - side) / 2, (h - side) / 2};
}
}  // namespace board
