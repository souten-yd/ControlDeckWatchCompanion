#include "Board.h"
#include <array>
#include <cassert>

constexpr auto watch = board::fit(466, 466);
static_assert(watch.left == 0 && watch.top == 0 && watch.zoom() == 1);
static_assert(watch.contains(465, 465) && watch.logicalX(465) == 465);
constexpr auto core = board::fit(320, 240);
static_assert(core.left == 40 && core.top == 0 && core.side == 240);
static_assert(!core.contains(39, 120) && !core.contains(280, 120));
static_assert(core.contains(40, 0) && core.contains(279, 239));
static_assert(core.logicalX(160) == 233 && core.logicalY(120) == 233);
static_assert(core.logicalX(40) == 0 && core.logicalX(279) < board::logicalSize);
namespace wide = board::landscape;
static_assert(wide::width == 320 && wide::height == 240);
static_assert(wide::stop.contains(246, 96) && wide::stop.contains(313, 139));
static_assert(!wide::stop.contains(245, 96) && !wide::stop.contains(314, 139));
static_assert(wide::stop.h >= 44 && wide::stop.w >= 44);
static_assert(wide::caption.y > wide::stop.y + wide::stop.h);
static_assert(wide::caption.x + wide::caption.w <= wide::width);
static_assert(wide::caption.y + wide::caption.h <= wide::height);
static_assert(wide::sidePanel.contains(240, 0) && wide::sidePanel.contains(319, 239));
static_assert(!wide::sidePanel.contains(239, 90));
static_assert(wide::sidePrimary.h >= 44 && wide::sideSecondary.h >= 44);
static_assert(!wide::sidePrimary.contains(280, 130));
static_assert(wide::supported(320, 240) && !wide::supported(240, 320) && !wide::supported(466, 466));
static_assert(wide::stageX + wide::stageRadius < wide::sidePanel.x);
static_assert(wide::stageX == wide::caption.x + wide::caption.w / 2);
static_assert(wide::stageY + wide::stageRadius < wide::caption.y - 8);
int main() {
  board::FrameLayout f;
  std::array<int,320> row{};
  int clears=0;
  const int staleSquare=17, native=39;
  assert(f.last(staleSquare,native)==nullptr);
  auto clear=[&]{row.fill(0); ++clears;};
  auto push=[&]{for (int x=core.left; x<core.left+core.side; ++x) row[x]=2;};
  f.presentSquare(clear,push);
  assert(!f.wide && clears==0 && *f.last(staleSquare,native)==17);
  for(int i=0;i<4;++i) { // Reader, News, Map and Approve share centered presentation
    row.fill(1);
    f.presentedWide();
    assert(*f.last(staleSquare,native)==39);
    f.presentSquare(clear,push);
    assert(!f.wide && clears==i+1 && *f.last(staleSquare,native)==17);
    for(int x=0;x<320;++x) assert(row[x] == (core.contains(x,0) ? 2 : 0));
    f.presentSquare(clear,push);
    assert(clears==i+1);
  }
}
