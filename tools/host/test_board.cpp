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
int main() {}
