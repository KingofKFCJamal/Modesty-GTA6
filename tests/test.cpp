#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cassert>
#include <vector>
int rects=0;void drawRect(float,float,float,float,unsigned){++rects;}
#include "../Filter.h"
static constexpr uint64_t listed[]{
#include "../Models.inc"
};
int main(){
 client={0,0,1000,1000};coverCount=1;covers[0]={400,400,600,600};
 assert(!visibleArea(.35f,.35f,.1f,.1f));assert(visibleArea(.1f,.1f,.1f,.1f));
 assert(blendColor(0x000000ff,0xffffffff)==0xbfbfbfff);
 Sample s;
 assert(renderMask(Blur,s,0,0,0,0)==None && rects==0);
 assert(renderMask(None,s,0,0,1,1)==None && rects==0);
 assert(renderMask(Bars,s,0,0,1,1)==Bars && rects==2);
 auto path=settings();
 auto ini=std::wstring(L"..\\Modesty.ini");
 Modes modes{readMode(ini),readMode(ini,L"Women",None),readMode(ini,L"Lucia",None)};
 assert(modes.choose(1,true,false)==Blur && modes.choose(1,false,false)==None);
 assert(modes.choose(1,true,true)==Blur && modes.choose(1,false,true)==Blur);
 for(auto id:{0x6B13B6B43F959856ull,0xFBF1DAE41545B75Dull}){
 assert(modes.choose(id,true,false)==Blur && modes.choose(id,false,false)==None);
 Modes independent{None,Blur,None};
 assert(independent.choose(id,true,false)==None && independent.choose(1,true,true)==None);
 }
 for(auto val:{L"blur",L"bars",L"NONE",L"invalid"}){
 assert(WritePrivateProfileStringW(L"Modesty",L"State",val,path.c_str()));
 assert(readMode(path)==(val[0]=='N'?None:val[1]=='l'?Blur:Bars));
 }
 uint32_t p[nx*ny]{};
 p[100]=0xffffff;
 assert(smooth(p,4,8)==0x0f0f0fff);
 assert(smooth(p,3,8)==0x0b0b0bff);
 assert(smooth(p,0,0)==255);

 // Every State-listed model stays listed, including both Nine1Nine dancers.
 for(auto id:{0x56B067BC55B53E42ull,0xFCEB0D55B80DCC92ull,0xE40E6405A4E8DE3Cull,0x710955AFAA454943ull})
  assert(std::find(std::begin(listed),std::end(listed),id)!=std::end(listed));

 // The screen read covers exactly the job rectangle.
 CaptureJob jobRect{};jobRect.pos={500,300};jobRect.width=400;jobRect.height=200;
 RECT area=captureArea(jobRect);
 assert(area.left==500&&area.top==300&&area.right==900&&area.bottom==500);

 // A marker pixel lands in the grid cell that covers it, at both corners.
 const int w=120,h=200;std::vector<uint32_t> screen(size_t(w)*h,0x40404040u);
 screen[5*w+5]=0x00f0f0f0;screen[195*w+115]=0x00f0f0f0;
 CaptureJob whole{};whole.pos={0,0};whole.width=w;whole.height=h;
 Patch patch{};patch.area={0,0,w,h};extract(patch,captureArea(whole),screen.data(),w,h);
 assert(patch.valid);
 auto red=[&](int x,int y){return (patch.colors[y][x]>>16)&255u;};
 int bx=0,by=0;for(int y=0;y<ny;y++)for(int x=0;x<nx;x++)if(red(x,y)>red(bx,by)){bx=x;by=y;}
 assert(bx==0&&by==0&&red(0,0)>0x60);
 assert(red(11,19)>0x60&&red(6,10)==0x40);

 // Stalest mask anchors a read; neighbours join only while the read stays within budget.
 client={0,0,1000,1000};coverCount=0;
 auto put=[&](int i,uint64_t token,RECT r,ULONGLONG stale){requests[i]={token,r,stale,false,{}};};
 put(0,11,{0,0,100,100},100);put(1,12,{10,10,110,110},50);put(2,13,{900,900,1000,1000},200);put(3,14,{500,500,600,600},0);requested=4;
 job.state.store(0);
 RECT region=selectSamples();
 assert(job.count==2&&job.patches[0].token==13&&job.patches[1].token==14);
 assert(region.left==500&&region.top==500&&region.right==1000&&region.bottom==1000);
 requests[2].stale=10;requests[3].stale=10;
 region=selectSamples();
 assert(job.count==2&&job.patches[0].token==11&&job.patches[1].token==12);
 assert(region.left==0&&region.top==0&&region.right==110&&region.bottom==110);

 // Masks under another window are never read.
 covers[0]={0,0,110,110};coverCount=1;
 selectSamples();
 assert(job.count==2&&job.patches[0].token==13&&job.patches[1].token==14);
 covers[0]={400,400,600,600};coverCount=0;

 // A finished read is released at the end of the frame, after every mask has read it.
 job.state.store(2);requested=0;sampleEnabled.store(false);
 finishSamples();
 assert(job.state.load()==0);
}
