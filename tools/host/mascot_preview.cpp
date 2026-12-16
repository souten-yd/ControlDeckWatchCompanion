// g++ -std=c++17 -Isrc tools/host/mascot_preview.cpp -o /tmp/mascot-preview
// /tmp/mascot-preview > stopwatch.svg; /tmp/mascot-preview core > cores3.svg
#include <cstdio>
#include <initializer_list>
#include "CoreS3Stage.h"
struct G {
 int n=0, w,h;
 void p(int x,int y) { if(x<0||x>=w||y<0||y>=h) __builtin_trap(); ++n; }
 static unsigned rgb(unsigned c){return ((c>>11)*255/31)<<16|((c>>5&63)*255/63)<<8|(c&31)*255/31;}
 void fillEllipse(int x,int y,int a,int b,unsigned c){p(x-a,y-b);p(x+a,y+b);printf("<ellipse cx='%d' cy='%d' rx='%d' ry='%d' fill='#%06X'/>",x,y,a,b,rgb(c));}
 void fillCircle(int x,int y,int r,unsigned c){fillEllipse(x,y,r,r,c);}
 void drawCircle(int x,int y,int r,unsigned c){p(x-r,y-r);p(x+r,y+r);printf("<circle cx='%d' cy='%d' r='%d' fill='none' stroke='#%06X'/>",x,y,r,rgb(c));}
 void fillRoundRect(int x,int y,int a,int b,int r,unsigned c){p(x,y);p(x+a-1,y+b-1);printf("<rect x='%d' y='%d' width='%d' height='%d' rx='%d' fill='#%06X'/>",x,y,a,b,r,rgb(c));}
 void drawLine(int x,int y,int a,int b,unsigned c){p(x,y);p(a,b);printf("<line x1='%d' y1='%d' x2='%d' y2='%d' stroke='#%06X' stroke-width='2'/>",x,y,a,b,rgb(c));}
};
int main(int argc,char**){bool round=argc==1;const int w=round?466:320,h=round?466:240;
 printf("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 %d %d'>",w*5,h*2);
 const char* names[]={"Idle","Record","Transcribe","Think","Speak","Approve","Error","Sleep","Notify","Happy"};
 for(int i=0;i<10;++i){
 printf("<g transform='translate(%d,%d)'>",(i%5)*w,(i/5)*h);
 if(round) printf("<circle cx='233' cy='233' r='232' fill='#101827'/>");
 else printf("<rect width='320' height='240' rx='12' fill='#101827'/>");
 G g{0,w,h};
 if(round) mascot::draw(g,w,h,static_cast<raincore::St>(i),715,0.72f,false);
 else {
   namespace b=board::landscape;
   g.fillRoundRect(b::status.x,b::status.y,b::status.w,b::status.h-1,0,0x212D);
   cores3stage::draw(g,static_cast<raincore::St>(i),715,0.72f,false);
   if(i==4) {
     g.fillRoundRect(b::caption.x,b::caption.y,b::caption.w,b::caption.h,11,0xFF9C);
     printf("<text x='120' y='201' fill='#182027' text-anchor='middle' font-family='sans-serif' font-size='15'>Speaking caption</text>");
   }
 }
 if(g.n<12) return 1;
 printf("<text x='%d' y='%d' fill='#FFFFFF' text-anchor='middle' font-family='sans-serif' font-size='18'>%s</text></g>",round?w/2:280,round?h*3/4:45,names[i]);
 }
 puts("</svg>");
}
