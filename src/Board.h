#pragma once

// Shared 466×466 UI, mapped without cropping onto the physical panel.
namespace board {
constexpr int logicalSize = 466;
struct Rect {
  int x, y, w, h;
  constexpr bool contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};
namespace landscape {
constexpr int width = 320, height = 240;
constexpr Rect sidePanel{240, 0, 80, 240};
constexpr Rect sidePrimary{244, 67, 72, 48};
constexpr Rect sideSecondary{244, 126, 72, 48};
constexpr int auxiliaryOffset = 1000;
constexpr Rect status{184, 18, 122, 132};
constexpr Rect caption{14, 154, 292, 68};
constexpr Rect stop{193, 96, 104, 44};
constexpr int mascotWidth = 184, mascotHeight = 206;
}  // namespace landscape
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
