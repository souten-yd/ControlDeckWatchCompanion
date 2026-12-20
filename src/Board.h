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
constexpr int stageX = 120, stageY = 90, stageRadius = 65, mascotSize = 198;
constexpr Rect status{240, 0, 80, 240};
constexpr Rect caption{10, 166, 220, 58};
constexpr Rect stop{246, 96, 68, 44};
constexpr int captionWidth = caption.w - 24;
constexpr bool supported(int w, int h) { return w == width && h == height; }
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
// A centered square does not overwrite margins of an earlier full-panel frame.
struct FrameLayout {
  bool wide = false, valid = false;
  void presentedWide() { wide = valid = true; }
  template<class Surface>
  Surface *last(Surface &square, Surface &native) const {
    return valid ? (wide ? &native : &square) : nullptr;
  }
  template<class Clear, class Push>
  void presentSquare(Clear clear, Push push) {
    if (wide) clear();
    push();
    wide = false;
    valid = true;
  }
};
constexpr Viewport fit(int w, int h) {
  const int side = w < h ? w : h;
  return {side, (w - side) / 2, (h - side) / 2};
}
}  // namespace board
