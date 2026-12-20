// g++ -std=c++17 -Isrc tools/host/mascot_preview.cpp -o /tmp/mascot-preview
// /tmp/mascot-preview [komugi|moja|kururi] [core] > out.svg   （引数なし = こむぎ・StopWatch の丸）
// 10 の状態を 2 行 5 列で出す。範囲の外へ描くと __builtin_trap。命令の数は標準エラーへ出す（状態ごとの最小〜最大）
#include <cstdio>
#include <cstring>
#include <cmath>
#include <initializer_list>
#include "CoreS3Stage.h"
struct G {
 int n=0, w,h;
 void p(int x,int y) { if(x<0||x>=w||y<0||y>=h) __builtin_trap(); }
 static unsigned rgb(unsigned c){return ((c>>11)*255/31)<<16|((c>>5&63)*255/63)<<8|(c&31)*255/31;}
 void fillEllipse(int x,int y,int a,int b,unsigned c){++n;p(x-a,y-b);p(x+a-1,y+b-1);printf("<ellipse cx='%d' cy='%d' rx='%d' ry='%d' fill='#%06X'/>",x,y,a,b,rgb(c));}
 void fillCircle(int x,int y,int r,unsigned c){fillEllipse(x,y,r,r,c);}  // 1 命令として数える（fillEllipse が数える）
 void drawCircle(int x,int y,int r,unsigned c){++n;p(x-r,y-r);p(x+r,y+r);printf("<circle cx='%d' cy='%d' r='%d' fill='none' stroke='#%06X'/>",x,y,r,rgb(c));}
 void fillRoundRect(int x,int y,int a,int b,int r,unsigned c){++n;p(x,y);p(x+a-1,y+b-1);printf("<rect x='%d' y='%d' width='%d' height='%d' rx='%d' fill='#%06X'/>",x,y,a,b,r,rgb(c));}
 void drawLine(int x,int y,int a,int b,unsigned c){++n;p(x,y);p(a,b);printf("<line x1='%d' y1='%d' x2='%d' y2='%d' stroke='#%06X' stroke-width='2'/>",x,y,a,b,rgb(c));}
 void fillTriangle(int x0,int y0,int x1,int y1,int x2,int y2,unsigned c){++n;p(x0,y0);p(x1,y1);p(x2,y2);printf("<polygon points='%d,%d %d,%d %d,%d' fill='#%06X'/>",x0,y0,x1,y1,x2,y2,rgb(c));}
 // 太線: 丸い端・太さ 2r（M5GFX の draw_wedgeline の r は半径）
 void drawWideLine(int x0,int y0,int x1,int y1,float r,unsigned c){++n;p(x0,y0);p(x1,y1);printf("<line x1='%d' y1='%d' x2='%d' y2='%d' stroke='#%06X' stroke-width='%g' stroke-linecap='round'/>",x0,y0,x1,y1,rgb(c),fmaxf(1.f,2*r));}
 // 弧: 度・0 度が 3 時・時計回り（SVG の y 下向きと同じ向き）。M5GFX と同じに角度を [0,360) へ寄せ、start>end なら 0 度をまたぐ
 void fillArc(int x,int y,int r0,int r1,float a0,float a1,unsigned c){++n;
  if(r0>r1){int t=r0;r0=r1;r1=t;}
  p(x-r1,y-r1);p(x+r1,y+r1);
  bool ring=fabsf(a0-a1)>=360;
  a0=fmodf(a0,360);a1=fmodf(a1,360);if(a0<0)a0+=360;if(a1<0)a1+=360;
  if(ring){printf("<path fill-rule='evenodd' fill='#%06X' d='M%d,%d a%d,%d 0 1,0 %d,0 a%d,%d 0 1,0 %d,0 M%d,%d a%d,%d 0 1,0 %d,0 a%d,%d 0 1,0 %d,0Z'/>",rgb(c),x-r1,y,r1,r1,2*r1,r1,r1,-2*r1,x-r0,y,r0,r0,2*r0,r0,r0,-2*r0);return;}
  float span=a1-a0;if(span<=0)span+=360;
  auto pt=[&](int r,float a,float&px,float&py){px=x+r*cosf(a*3.14159265f/180);py=y+r*sinf(a*3.14159265f/180);};
  float ox0,oy0,ox1,oy1,ix0,iy0,ix1,iy1;pt(r1,a0,ox0,oy0);pt(r1,a0+span,ox1,oy1);pt(r0,a0,ix0,iy0);pt(r0,a0+span,ix1,iy1);
  int large=span>180?1:0;
  printf("<path fill='#%06X' d='M%.2f,%.2f A%d,%d 0 %d,1 %.2f,%.2f L%.2f,%.2f A%d,%d 0 %d,0 %.2f,%.2f Z'/>",rgb(c),ox0,oy0,r1,r1,large,ox1,oy1,ix1,iy1,r0,r0,large,ix0,iy0);
 }
};
template<class F> static void sheet(bool round,int w,int h,F f,const char*who){
 printf("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 %d %d'><rect width='100%%' height='100%%' fill='#000'/>",w*5,h*2);
 const char* names[]={"Idle","Record","Transcribe","Think","Speak","Approve","Error","Sleep","Notify","Happy"};
 int mn=1<<30,mx=0;
 for(int i=0;i<10;++i){
  printf("<g transform='translate(%d,%d)'>",(i%5)*w,(i/5)*h);
  if(round) printf("<circle cx='233' cy='233' r='232' fill='#101827'/>");
  else printf("<rect width='320' height='240' rx='12' fill='#101827'/>");
  // 声は固定の 0.72（Speak の口・Rec の波）。時刻はアニメの途中の 1 点
  G g{0,w,h}; f(g,w,h,static_cast<raincore::St>(i),21000u,0.72f,false);
  if(g.n<12) {fprintf(stderr,"too few\n"); }
  if(g.n<mn)mn=g.n;
  if(g.n>mx)mx=g.n;
  fprintf(stderr,"%s %s %d\n",who,names[i],g.n);
  printf("<text x='%d' y='%d' fill='#FFFFFF' text-anchor='middle' font-family='sans-serif' font-size='18'>%s</text></g>",w/2,h-10,names[i]);
 }
 puts("</svg>");
 fprintf(stderr,"%s prims min=%d max=%d\n",who,mn,mx);
}
int main(int argc,char**argv){
 const char*who=argc>1&&strcmp(argv[1],"core")!=0?argv[1]:"komugi";
 bool core=false;for(int i=1;i<argc;++i)if(!strcmp(argv[i],"core"))core=true;
 const bool round=!core;const int w=round?466:320,h=round?466:240;
 if(!strcmp(who,"moja")) sheet(round,w,h,[](G&g,int w,int h,raincore::St s,uint32_t n,float v,bool b){if(w==320) cores3stage::draw(g,s,n,v,b,4); else mascot::drawKind(g,4,w,h,s,n,v,b);},who);
 else if(!strcmp(who,"kururi")) sheet(round,w,h,[](G&g,int w,int h,raincore::St s,uint32_t n,float v,bool b){if(w==320) cores3stage::draw(g,s,n,v,b,5); else mascot::drawKind(g,5,w,h,s,n,v,b);},who);
 else sheet(round,w,h,[](G&g,int w,int h,raincore::St s,uint32_t n,float v,bool b){if(w==320) cores3stage::draw(g,s,n,v,b); else mascot::drawKind(g,3,w,h,s,n,v,b);},who);
}
