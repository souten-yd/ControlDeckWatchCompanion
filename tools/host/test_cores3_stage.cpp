// Host pixel fixture for the same stage renderer called by CoreS3 firmware.
#include <array>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include "CoreS3Stage.h"
namespace core = board::landscape;
struct Raster {
  std::array<uint16_t, core::width * core::height> p{};
  void pixel(int x, int y, uint16_t c) {
    assert(x >= 0 && x < core::width && y >= 0 && y < core::height);
    p[y * core::width + x] = c;
  }
  uint16_t at(int x, int y) const { return p[y * core::width + x]; }
  void fillEllipse(int x, int y, int rx, int ry, uint16_t c) {
    if (!rx || !ry) return;
    for (int j=-ry; j<=ry; ++j)
      for (int i=-rx; i<=rx; ++i)
        if (i*i*ry*ry + j*j*rx*rx <= rx*rx*ry*ry) pixel(x+i,y+j,c);
  }
  void fillCircle(int x, int y, int r, uint16_t c) { fillEllipse(x,y,r,r,c); }
  void drawCircle(int x, int y, int r, uint16_t c) {
    for (int j=-r; j<=r; ++j)
      for (int i=-r; i<=r; ++i) {
        int d=i*i+j*j;
        if (d <= r*r && d >= (r-1)*(r-1)) pixel(x+i,y+j,c);
      }
  }
  void fillRoundRect(int x,int y,int w,int h,int,uint16_t c) {
    for (int j=y; j<y+h; ++j) for (int i=x; i<x+w; ++i) pixel(i,j,c);
  }
  void drawLine(int x,int y,int a,int b,uint16_t c) {
    int n=std::max(abs(a-x),abs(b-y));
    for (int i=0;i<=n;++i) pixel(n ? x+(a-x)*i/n : x, n ? y+(b-y)*i/n : y,c);
  }
};
int main() {
  using raincore::St;
  const St sequence[] = {St::Idle,St::Rec,St::Asr,St::Think,St::Speak,St::Happy,St::Idle,St::Error,St::Approve};
  for (auto state : sequence) {
    for (uint32_t time=0; time<2000; time+=113) {
      Raster g;
      cores3stage::draw(g,state,time,0.8f,false);
      const auto halo = g.at(core::stageX-core::stageRadius,core::stageY);
      assert(halo && halo == g.at(core::stageX+core::stageRadius,core::stageY));
      assert(halo == g.at(core::stageX,core::stageY-core::stageRadius));
      int left=core::width,right=-1;
      for (int y=0;y<core::height;++y) for (int x=0;x<core::width;++x) {
        auto c=g.at(x,y);
        if (x>=core::sidePanel.x || y>=core::caption.y-8) assert(c==0);
        if(c==0xFF58) {left=std::min(left,x); right=std::max(right,x);}
      }
      assert(left<right && left+right==2*core::stageX);
    }
  }
  std::puts("CoreS3 stage: stable ring and Komugi across nine states; rail and caption clear");
}
