#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cassert>
int rects=0;void drawRect(float,float,float,float,unsigned){++rects;}
#include "../Filter.h"
namespace MISC {int GET_GAME_TIMER(){return 1;} float GET_FRAME_TIME(){return .016f;}}
namespace CAM {BOOL IS_SCREEN_FADED_IN(){return TRUE;}}
struct VhPad{int buttons;};
bool getPadState(VhPad*){return false;}
int getGameVersion(){return 0;}
void* getGameBase(){return nullptr;}
#include "../HudVisibility.h"
int main(){
 HudVisibility gate;
 assert(gate.visible(500,false,false,.016f));
 assert(!gate.visible(510,true,false,.016f));
 assert(!gate.visible(900,false,true,.016f));
 assert(!gate.visible(1100,false,false,.016f));
 assert(gate.visible(1141,false,false,.016f));
 assert(!gate.visible(1500,false,false,0));
 assert(gate.visible(1750,false,false,.016f));
 uintptr_t methods[8]{},component[10]{},table[2]{};
 methods[5]=0x04df8430;
 component[0]=uintptr_t(methods);
 reinterpret_cast<unsigned char*>(component)[0x3a]=2;
 table[1]=uintptr_t(component);
 for(unsigned key:{0x01c46ad2u,0x8646b488u}){
  table[0]=key;assert(componentVisible(0,uintptr_t(table),1,key));
 }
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
}




