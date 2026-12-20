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
  void fillTriangle(int x,int y,int a,int b,int u,int v,uint16_t c) {
    drawLine(x,y,a,b,c); drawLine(a,b,u,v,c); drawLine(u,v,x,y,c);
  }
  void drawWideLine(int x,int y,int a,int b,float r,uint16_t c) {
    const int n=std::max(abs(a-x),abs(b-y));
    for(int i=0;i<=n;++i)
      fillCircle(n ? x+(a-x)*i/n : x,n ? y+(b-y)*i/n : y,std::max(1,(int)r),c);
  }
  void fillArc(int x,int y,int lo,int hi,float a,float b,uint16_t c) {
    for(float t=a;t<=b;t+=2) for(int r=lo;r<=hi;++r)
      pixel(x+(int)lroundf(r*cosf(t*0.0174532925f)),
            y+(int)lroundf(r*sinf(t*0.0174532925f)),c);
  }
};
int main() {
  using raincore::St;
  const St sequence[] = {St::Idle,St::Rec,St::Asr,St::Think,St::Speak,St::Happy,St::Idle,St::Error,St::Approve};
  for (int kind : {3,4,5}) for (auto state : sequence) {
    for (uint32_t time=0; time<2000; time+=113) {
      Raster g;
      cores3stage::draw(g,state,time,0.8f,false,kind);
      const auto halo = g.at(core::stageX-core::stageRadius,core::stageY);
      assert(halo && halo == g.at(core::stageX+core::stageRadius,core::stageY));
      assert(halo == g.at(core::stageX,core::stageY-core::stageRadius));
      int left=core::width,right=-1;
      bool properFur = false;
      const uint16_t fur = kind == 4 ? mfx::c565(0x6FD9A8) :
          kind == 5 ? mfx::c565(0xB6A0FF) : 0xFF58;
      for (int y=0;y<core::height;++y) for (int x=0;x<core::width;++x) {
        auto c=g.at(x,y);
        properFur |= c == fur;
        if (x>=core::sidePanel.x || y>=core::caption.y-8) assert(c==0);
        if(c==0xFF58) {left=std::min(left,x); right=std::max(right,x);}
      }
      if (kind==3) assert(left<right && left+right==2*core::stageX);
      if (state==St::Idle) assert(properFur);
    }
  }
  std::puts("CoreS3 stage: stable ring and all three mascots across nine states; rail and caption clear");
}
