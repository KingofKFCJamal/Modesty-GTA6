#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <vector>
int rects=0;float rx[4],ry[4],rw[4],rh[4];
void drawRect(float x,float y,float w,float h,unsigned){rx[rects]=x;ry[rects]=y;rw[rects]=w;rh[rects]=h;++rects;}
#include "../Filter.h"
#include "../Sight.h"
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

 // The chest bar reaches to below the bust and the hips bar from the waist to below the crotch,
 // with a strip of waist between them and never under four pixels at the bottom; Lower adds to
 // both bottoms. A bar is drawn only when the camera has a line to it.
 auto nearEnough=[&](float a,float b){return fabsf(a-b)<1e-6f;};
 auto path=settings();
 auto ini=std::wstring(L"..\\Modesty.ini");
 lower=0;rects=0;
 assert(renderMask(Bars,s,.2f,.3f,.2f,.4f)==Bars && rects==2);
 assert(nearEnough(ry[0],.348f) && nearEnough(rh[0],.188f) && nearEnough(ry[1],.54f) && nearEnough(rh[1],.132f));
 assert(ry[0]+rh[0]<ry[1]);                                                     // the strip of waist shows
 rects=0;assert(renderMask(Bars,s,.2f,.3f,.2f,.01f,Hips)==Bars && rects==1 && nearEnough(rh[0],.0072f));
 rects=0;assert(renderMask(Bars,s,.2f,.3f,.2f,.4f,Chest)==Bars && rects==1 && nearEnough(ry[0],.348f) && nearEnough(rh[0],.188f));
 rects=0;assert(renderMask(Bars,s,.2f,.3f,.2f,.4f,0)==None && rects==0);
 lower=.08f;rects=0;
 assert(renderMask(Bars,s,.2f,.3f,.2f,.4f)==Bars && nearEnough(ry[0],.348f) && nearEnough(rh[0],.216f) && nearEnough(ry[1],.54f) && nearEnough(rh[1],.16f));
 rects=0;assert(renderMask(Bars,s,.2f,.3f,.2f,.4f,Both,.75f)==Bars && rects==2);
 assert(nearEnough(ry[1],.54f) && nearEnough(ry[1]+rh[1],.75f));
 rects=0;assert(renderMask(Bars,s,.2f,.3f,.2f,.4f,Hips,.75f)==Bars && rects==1 && nearEnough(ry[0]+rh[0],.75f));
 rects=0;assert(renderMask(Bars,s,.2f,.3f,.2f,.4f,Both,1.4f)==Bars && nearEnough(ry[1]+rh[1],1.f));
 assert(nearEnough(readShare(ini,L"Lower",0.f),0.f) && nearEnough(readShare(ini,L"Unset",.08f),.08f));
 assert(WritePrivateProfileStringW(L"Modesty",L"Lower",L"999",path.c_str()) && readShare(path,L"Lower",.08f)==.5f);
 assert(WritePrivateProfileStringW(L"Modesty",L"Lower",L"-5",path.c_str()) && readShare(path,L"Lower",.08f)==0.f);
 lower=0;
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

 // A part's first question is always asked; a later one waits for its age and the frame's allowance.
 Sights<int,int,16> sights;int asks=0;auto ask=[&](int,int,int spot){++asks;return spot>=0;};
 sights.newFrame();
 assert(sights.seen(1,0,5,0,false,ask) && asks==1);           // first: asked, even at tick 0
 assert(sights.seen(1,0,-5,10,false,ask) && asks==1);         // 10 ms on: the answer is kept
 assert(!sights.seen(1,0,-5,150,false,ask) && asks==2);       // 150 ms: asked again, now shut
 assert(!sights.seen(1,0,5,160,false,ask) && asks==2);        // 10 ms on: kept
 assert(sights.seen(1,0,5,210,false,ask) && asks==3);         // a shut part is asked again at 60 ms
 assert(sights.seen(1,0,5,260,true,ask) && asks==3);          // moving: 50 ms is still fresh
 assert(sights.seen(1,0,5,270,true,ask) && asks==4);          // moving: asked at 60 ms
 assert(sights.seen(1,1,5,270,false,ask) && asks==5);         // the other part is asked apart
 assert(sights.shut==1);
 Sights<int,int,16> crowd;int asked=0;auto open=[&](int,int,int){++asked;return true;};crowd.newFrame();
 for(int k=1;k<=13;k++)assert(crowd.seen(k,0,0,1,false,open) && asked==k);  // a first question is never held back
 assert(crowd.openLeft==12);
 for(int k=1;k<=12;k++)assert(crowd.seen(k,0,0,200,false,open) && asked==13+k);
 assert(crowd.openLeft==0);
 assert(crowd.seen(13,0,0,200,false,open) && asked==25);      // none left: the kept answer, no question
 crowd.newFrame();
 assert(crowd.seen(13,0,0,210,false,open) && asked==26);      // a new frame asks it
 Sights<int,int,2> pair;int pairAsks=0;auto openToo=[&](int,int,int){++pairAsks;return true;};pair.newFrame();
 pair.seen(1,0,0,1000,false,openToo);pair.seen(2,0,0,1001,false,openToo);
 pair.seen(3,0,0,1050,false,openToo);assert(pairAsks==3);    // full: the part asked longest ago gives way
 assert(pair.seen(2,0,0,1051,false,openToo) && pairAsks==3); // 2 is still known and fresh
 assert(pair.seen(1,0,0,1052,false,openToo) && pairAsks==4); // 1 was let go: asked again
}
