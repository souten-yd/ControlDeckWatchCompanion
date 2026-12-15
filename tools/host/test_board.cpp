#include "Board.h"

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
static_assert(wide::stop.contains(193, 96) && wide::stop.contains(296, 139));
static_assert(!wide::stop.contains(192, 96) && !wide::stop.contains(297, 139));
static_assert(wide::stop.h >= 44 && wide::stop.w >= 44);
static_assert(wide::caption.y > wide::stop.y + wide::stop.h);
static_assert(wide::caption.x + wide::caption.w <= wide::width);
static_assert(wide::caption.y + wide::caption.h <= wide::height);
static_assert(wide::sidePanel.contains(240, 0) && wide::sidePanel.contains(319, 239));
static_assert(!wide::sidePanel.contains(239, 90));
static_assert(wide::sidePrimary.h >= 44 && wide::sideSecondary.h >= 44);
static_assert(!wide::sidePrimary.contains(280, 130));
int main() {}
