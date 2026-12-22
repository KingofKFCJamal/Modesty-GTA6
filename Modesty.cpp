#define NOMINMAX
#include "natives.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include "HudVisibility.h"
#include "Filter.h"
static constexpr uint64_t models[]={
#include "Models.inc"
};
struct Target {Ped p; ULONGLONG seen; Mode mode; ULONGLONG check; Sample sample{}; bool dancer=false; unsigned id=0,frames=0,off=0,hidden=0,blocked=0,waiting=0,covered=0; bool special=false; ULONGLONG focus=0; Vector3 pos{}; bool known=false;};
struct Point {alignas(16) float x[4]{},y[4]{};};
#include <cstdio>
static unsigned waiting,hidden,nearby,matched,drawn,backup,blurred,tracked;
static constexpr uint64_t femaleIds[]={
#include "Female.inc"
};
static bool held(int k){return (GetAsyncKeyState(k)&0x8000)!=0;}
static Vector3 eye,rot;
static float focal,ratio;
static bool diagnostic,moved;
static float sep(Vector3 a,Vector3 b){
 float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
 return sqrtf(x*x+y*y+z*z);
}
static void updateCamera(){
 eye=CAM::GET_FINAL_RENDERED_CAM_COORD();rot=CAM::GET_FINAL_RENDERED_CAM_ROT(2);
 float f=CAM::GET_FINAL_RENDERED_CAM_FOV();
 focal=(f>1&&f<175)?.5f/tanf(f*.00872664626f):0.f;
 ratio=float(client.right-client.left)/std::max<LONG>(1,client.bottom-client.top);
 static Vector3 was{};static Vector3 old{};static bool first=true;
 moved=first||fabsf(rot.z-old.z)+fabsf(rot.x-old.x)+fabsf(rot.y-old.y)>.01f||sep(eye,was)>.5f;
 was=eye;old=rot;first=false;
 static ULONGLONG next=0;diagnostic=GetTickCount64()>=next;
 if(diagnostic){
  next=GetTickCount64()+6000;char s[200];sprintf_s(s,"Cam18 eye=%.3f %.3f %.3f rot=%.4f %.4f %.4f fov=%.2f",eye.x,eye.y,eye.z,rot.x,rot.y,rot.z,f);logLine(s);
 }
}
bool project(Vector3 v,Point& p){
 if(!focal||fabsf(rot.z)>6.3f||fabsf(rot.x)>1.7f)return GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(v,Any(p.x),Any(p.y))&&*p.x>=0&&*p.x<=1&&*p.y>=0&&*p.y<=1;
 float dx=v.x-eye.x,dy=v.y-eye.y,dz=v.z-eye.z;
 float x=dx*cosf(rot.z)+dy*sinf(rot.z),y=dy*cosf(rot.z)-dx*sinf(rot.z);
 float depth=y*cosf(rot.x)+dz*sinf(rot.x);
 if(!(depth>.1f))return false;
 float up=dz*cosf(rot.x)-y*sinf(rot.x);
 *p.x=.5f+(x*cosf(rot.y)-up*sinf(rot.y))*focal/(ratio*depth);
 *p.y=.5f-(up*cosf(rot.y)+x*sinf(rot.y))*focal/depth;
 return *p.x>-.15f&&*p.x<1.15f&&*p.y>-.15f&&*p.y<1.15f;
}
static unsigned hashName(const char* name){
 unsigned h=0;for(;*name;name++){h+=*name;h+=h<<10;h^=h>>6;}
 h+=h<<3;h^=h>>11;return h+(h<<15);
}
// True only for a cached position well outside the view, so a skipped target was not on screen.
static bool outside(Vector3 v){
 if(!focal||fabsf(rot.z)>6.3f||fabsf(rot.x)>1.7f)return false;
 float dx=v.x-eye.x,dy=v.y-eye.y,dz=v.z-eye.z;
 float x=dx*cosf(rot.z)+dy*sinf(rot.z),y=dy*cosf(rot.z)-dx*sinf(rot.z);
 float depth=y*cosf(rot.x)+dz*sinf(rot.x);
 if(depth<-.5f)return true;
 float up=dz*cosf(rot.x)-y*sinf(rot.x);
 float sx=.5f+(x*cosf(rot.y)-up*sinf(rot.y))*focal/(ratio*depth),sy=.5f-(up*cosf(rot.y)+x*sinf(rot.y))*focal/depth;
 return sx<-.9f||sx>1.9f||sy<-.8f||sy>1.8f;
}
static bool skeleton(Ped p,Sample& s,Vector3 base,Vector3& a,Vector3& b){
 auto now=GetTickCount64();
 if(s.boneA<0&&now>=s.retry){
  s.retry=now+2500;
  static int reports=0;
  for(int k=0;k<4;k++){
   int lo=k<2?ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p,hashName("skel_pelvis")):PED::GET_PED_BONE_INDEX(p,k==2?56200:0x2e28);
   int hi=k<2?ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p,hashName(k?"skel_spine2":"skel_spine3")):PED::GET_PED_BONE_INDEX(p,k==2?14413:0x60f2);
   if(reports<12){char buf[130];sprintf_s(buf,"Modesty skeleton method=%d pelvis=%d spine=%d",k,lo,hi);logLine(buf);reports++;}
   if(lo<0||hi<0||lo==hi||lo>=1024||hi>=1024)continue;
   s.boneA=lo;s.boneB=hi;break;
  }
 }
 if(s.boneA<0)return false;
 a=ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p,s.boneA);
 b=ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p,s.boneB);
 float d=sep(a,b);
 if(d>.14f&&d<.85f&&sep(a,base)<1.7f&&sep(b,base)<1.9f){++tracked;return true;}
 s.boneA=-1;s.retry=now+1200;return false;
}

void cover(Ped p,Mode mode,Sample& cache,Target* track=nullptr){
 bool trace=track&&track->dancer;
 if(trace)++track->frames;
 auto v=ENTITY::GET_ENTITY_COORDS(p,TRUE);
 Vector3 hip{},chest{};
 bool pose=skeleton(p,cache,v,hip,chest);
 if(pose)v={(hip.x+chest.x)*.5f,(hip.y+chest.y)*.5f,(hip.z+chest.z)*.5f};
 if(track){track->pos=v;track->known=true;}
 Point center;
 if(!project(v,center)){
  if(!pose||(!project(hip,center)&&!project(chest,center))){if(trace)++track->off;return;}
 }
 if(ENTITY::IS_ENTITY_OCCLUDED(p)){++hidden;if(trace)++track->hidden;return;}
 auto tick=GetTickCount64();
 if(track)track->focus=tick;
 float x=*center.x,y=*center.y;
 float aspect=float(client.right-client.left)/std::max<LONG>(1,client.bottom-client.top);
 if(aspect<.2f)return;
 float r=0,cx=x,cy=y;
 auto probe=[&](float dx,float dy,float dz){
  Point pt; Vector3 q=v;q.x+=dx;q.y+=dy;q.z+=dz;
  if(!project(q,pt))return;
  float u=(*pt.x-x)*aspect,d=*pt.y-y;
  r=std::max(r,sqrtf(u*u+d*d));
  if(!pose&&dz>0){cx+=(*pt.x-x)*.12f;cy+=d*.12f;}
 };
 probe(0,0,.55f);probe(0,0,-.55f);
 probe(.55f,0,0);probe(0,.55f,0);
 if(x>.9f||x<.1f||y>.9f||y<.1f||r==0){probe(-.55f,0,0);probe(0,-.55f,0);}
 if(r<=0&&tick-cache.last<100)r=cache.radius;
 if(r<=0)return;
 r=std::clamp(r,.006f,.60f);
 if(tick-cache.last<100&&fabsf(cache.radius-r)<r*.25f)r=std::max(r,.6f*r+.4f*cache.radius);
 cache.radius=r;cache.last=tick;
 float width=r*1.38f/aspect;
 float top=r*1.4f,bottom=r*1.31f;
 Point pa,pb;
 if(pose&&project(hip,pa)&&project(chest,pb)){
  cx=(*pa.x+*pb.x)*.5f;cy=(*pa.y+*pb.y)*.5f;
  width=fabsf(*pa.x-*pb.x)*.5f+1.1f*r/aspect;
  top=bottom=fabsf(*pa.y-*pb.y)*.5f+.87f*r;
 }
 float l=std::max(0.f,cx-width),t=std::max(0.f,cy-top);
 float w=std::min(1.f,cx+width)-l,h=std::min(1.f,cy+bottom)-t;
 if(w>0&&h>0&&!visibleArea(l,t,w,h)){if(trace)++track->blocked;return;}
 if(w>0&&h>0){
  Mode result=renderMask(mode,cache,l,t,w,h);
  if(result!=None){++drawn;if(trace)++track->covered;}else{++waiting;if(trace)++track->waiting;}
  if(result==Blur)++blurred;
 }
}
Mode classify(Ped p,const Modes& modes,bool* dancer=nullptr,bool* listed=nullptr){
 auto id=vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull,p);
 if(dancer)*dancer=id==0x56B067BC55B53E42ull||id==0xFCEB0D55B80DCC92ull||id==0xE40E6405A4E8DE3Cull;
 bool special=std::find(std::begin(models),std::end(models),id)!=std::end(models);
 if(listed)*listed=special;
 bool known=std::find(std::begin(femaleIds),std::end(femaleIds),id)!=std::end(femaleIds);
 Mode result=modes.choose(id,known||(PED::IS_PED_HUMAN(p)&&!PED::IS_PED_MALE(p)),special);
 static uint64_t seen[128]{};static int count=0;
 if(count<128&&std::find(seen,seen+count,id)==seen+count){
  seen[count++]=id;char buf[110];sprintf_s(buf,"Modesty model %016llX mode=%s",id,result==Blur?"blur":result==Bars?"bars":"none");logLine(buf);
 }
 return result;
}
void run(){
 HudVisibility hud;
 bool suppressed=false;
 static Sample playerSample;
 std::vector<Target> list;list.reserve(maxPatches);
 auto ini=settings(); Modes config{readMode(ini),readMode(ini,L"Women",None),readMode(ini,L"Lucia",None)}; int cycle=0; bool prev=false;
 unsigned i=0,frame=0;
 ULONGLONG msg=GetTickCount64()+3000;
 logLine("Modesty experimental 0.22 Lite loaded");
 for(;;){
  scriptWait(0);
  auto now=GetTickCount64();
  ++frame;
  if(!hud.gameplay()){
   if(!suppressed){
    suppressed=true;
    sampleEnabled.store(false);
    ++epoch;requested=0;
    playerSample=Sample{};
    for(auto& t:list)t.sample=Sample{};
    msg=0;
    logLine("Modesty 0.22 rendering suspended");
   }
   prev=held(VK_OEM_4);
   continue;
  }
  if(suppressed){
   suppressed=false;
   sampleEnabled.store(true);
   logLine("Modesty 0.22 gameplay resumed");
  }
  DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
  bool focused=pid==GetCurrentProcessId();
  if(!beginFrame()){prev=false;continue;}
  focused=GetForegroundWindow()==gameWindow;
  bool key=focused&&held(VK_OEM_4);
  static ULONGLONG report=0;
  if(now>=report){
   char buf[260];sprintf_s(buf,"Modesty 0.22 cycle=%d nearby=%u matched=%u list=%u masks=%u blurred=%u skeleton=%u waiting=%u hidden=%u",cycle,nearby,matched,(unsigned)list.size(),drawn,blurred,tracked,waiting,hidden);
   logLine(buf);
   for(auto& t:list)if(t.dancer&&t.frames){
    sprintf_s(buf,"Modesty dancer #%u frames=%u outside=%u hidden=%u blocked=%u waiting=%u drawn=%u",t.id,t.frames,t.off,t.hidden,t.blocked,t.waiting,t.covered);logLine(buf);
    t.frames=t.off=t.hidden=t.blocked=t.waiting=t.covered=0;
   }
   report=now+10000;waiting=hidden=0;nearby=matched=drawn=blurred=backup=tracked=0;
  }
  if(focused&&!coverCount&&held(VK_OEM_6)){drawRect(0,0,1,1,0x101015FF);continue;}
  if(key&&!prev){cycle=(cycle+1)%4;for(auto& t:list)t.check=0;msg=now+2000;}
  prev=key;
  if(focused&&now<msg&&visibleArea(.04f,.12f,.35f,.04f))drawText(cycle==0?"Modesty 0.22 Lite INI":cycle==1?"Modesty BLUR":cycle==2?"Modesty OFF":"Modesty BARS",.04f,.12f,.025f,0xffffffff,0);
  if(cycle==2)continue;
  Modes modes=config;
  if(cycle)for(Mode* m:{&modes.special,&modes.women,&modes.lucia})if(*m!=None)*m=cycle==1?Blur:Bars;

  updateCamera();
  auto me=PLAYER::PLAYER_PED_ID();
  if(!me.valid()||!ENTITY::DOES_ENTITY_EXIST(me)){list.clear();continue;}
  startSamples();
  Mode playerMode=classify(me,modes);
  static Ped previous{}; if(previous!=me){previous=me;playerSample={};} if(playerMode!=None)cover(me,playerMode,playerSample);
  auto origin=ENTITY::GET_ENTITY_COORDS(me,TRUE);
  auto add=[&](Ped p,bool direct=false){
   if(!p.valid()||p==me||!ENTITY::DOES_ENTITY_EXIST(p))return;
   ++nearby;
   auto it=std::find_if(list.begin(),list.end(),[&](const Target& t){return t.p==p;});
   if(it!=list.end()){it->seen=now;++matched;return;}
   bool dancer=false,special=false; Mode selected=classify(p,modes,&dancer,&special);
   if(selected==None)return;
   ++matched;
   // A full list gives up the slot that has been off screen or behind cover the longest.
   if(list.size()>=maxPatches){
    if(!direct&&!special)return;
    list.erase(std::min_element(list.begin(),list.end(),[](const Target& a,const Target& b){return a.special!=b.special?a.special<b.special:a.focus<b.focus;}));
   }
   static unsigned serial=0;list.push_back({p,now,selected,now+1200,{},dancer,++serial});
   list.back().special=special;
  };
  for(int j=0;j<3;j++){
   auto q=origin;
   static unsigned farIndex=0;bool farScan=j>=2;
   int k=farScan?(farIndex++*37)%169:i++%49;
   float step=(i/98)%2?2.f:4.f;
   if(farScan){q.x+=(k%13-6)*11.5f;q.y+=(k/13-6)*11.5f;}
   else{q.x+=(k%7-3)*step+sinf(i*1.7f);q.y+=(k/7-3)*step+cosf(i*2.1f);}
   alignas(16) Ped out[4]{};
   if(PED::GET_CLOSEST_PED(q,farScan?10.f:5.f,TRUE,(i/49)%2,Any(out),FALSE,TRUE,TRUE,FALSE))add(out[0]);
  }
  static unsigned dense=0;
  if(++dense){
   auto q=origin;float theta=dense*1.19998f,dist=1.f+(dense%17);
   q.z+=float(int((dense/17)%4)-1)*1.15f;
   q.x+=dist*cosf(theta);q.y+=dist*sinf(theta);
   alignas(16) Ped out[4]{};
   if(PED::GET_CLOSEST_PED(q,3.3f,TRUE,TRUE,Any(out),FALSE,TRUE,TRUE,(dense%3)==0))add(out[0]);
  }
  static int rays[3]{};
  static unsigned step=0,probes=0,hits=0;
  for(int& ray:rays){
   if(ray){
    alignas(16) uint64_t hit[4]{};alignas(16) Vector3 pt[4]{},normal[4]{};alignas(16) Entity obj[4]{};
    auto status=SHAPETEST::GET_SHAPE_TEST_RESULT(ray,Any(hit),Any(pt),Any(normal),Any(obj),FALSE);
    if(status==1)continue;
    ray=0;
    if(status==2&&hit[0]&&obj[0].valid()&&obj[0]!=me&&ENTITY::DOES_ENTITY_EXIST(obj[0])&&ENTITY::IS_ENTITY_A_PED(obj[0])){
     ++hits;
     auto p=obj[0];add(p,true);
     static Ped found[128]{};static unsigned count=0;
     if(count<128&&std::find(found,found+count,p)==found+count){
      found[count++]=p;Point screen{};project(pt[0],screen);char msg[180];
      sprintf_s(msg,"View20 model=%016llX male=%d hidden=%d hit=%.3f %.3f",vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull,p),!!PED::IS_PED_MALE(p),!!ENTITY::IS_ENTITY_OCCLUDED(p),*screen.x,*screen.y);logLine(msg);
     }
    }
   }
   if(!focal)continue;
   unsigned k=(step++*29)%85;
   float side=(int(k%17)-8)*.055f*ratio/focal;
   float up=(2-int(k/17))*.105f/focal;
   float front=cosf(rot.x)-up*sinf(rot.x);
   Vector3 end{eye.x+20*(side*cosf(rot.z)-front*sinf(rot.z)),eye.y+20*(side*sinf(rot.z)+front*cosf(rot.z)),eye.z+20*(sinf(rot.x)+up*cosf(rot.x))};
   ray=SHAPETEST::START_SHAPE_TEST_CAPSULE(eye,end,.085f,12,me,7);
   ++probes;
  }
  if(diagnostic){char s[100];sprintf_s(s,"View20 probes=%u hits=%u",probes,hits);logLine(s);probes=hits=0;}
  list.erase(std::remove_if(list.begin(),list.end(),[&](const Target& t){
   if(!ENTITY::DOES_ENTITY_EXIST(t.p))return true;
   if(now-t.seen>8500&&now>=t.check)return sep(origin,ENTITY::GET_ENTITY_COORDS(t.p,TRUE))>40.f;
   return false;
  }),list.end());
  for(auto& t:list)if(t.p!=me){
   if(now>=t.check){t.mode=classify(t.p,modes,&t.dancer,&t.special);t.check=now+1200;}
   if(t.mode==None)continue;
   if(t.known&&!moved&&(t.id%8)!=frame%8&&outside(t.pos))continue;
   cover(t.p,t.mode,t.sample,&t);
  }
  finishSamples();
 }
}
BOOL WINAPI DllMain(HMODULE m,DWORD reason,LPVOID){
 if(reason==DLL_PROCESS_ATTACH){plugin=m;DisableThreadLibraryCalls(m);scriptRegister(m,run);}
 if(reason==DLL_PROCESS_DETACH)scriptUnregister(m);
 return TRUE;
}
