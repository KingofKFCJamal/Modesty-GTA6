#define NOMINMAX
#include "natives.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include "HudVisibility.h"
#include "Filter.h"
#include "Sight.h"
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
bool project(Vector3 v,Point& p,bool wide=false){
 if(!focal||fabsf(rot.z)>6.3f||fabsf(rot.x)>1.7f)return GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(v,Any(p.x),Any(p.y))&&(wide||(*p.x>=0&&*p.x<=1&&*p.y>=0&&*p.y<=1));
 float dx=v.x-eye.x,dy=v.y-eye.y,dz=v.z-eye.z;
 float x=dx*cosf(rot.z)+dy*sinf(rot.z),y=dy*cosf(rot.z)-dx*sinf(rot.z);
 float depth=y*cosf(rot.x)+dz*sinf(rot.x);
 if(!(depth>.1f))return false;
 float up=dz*cosf(rot.x)-y*sinf(rot.x);
 *p.x=.5f+(x*cosf(rot.y)-up*sinf(rot.y))*focal/(ratio*depth);
 *p.y=.5f-(up*cosf(rot.y)+x*sinf(rot.y))*focal/depth;
 return wide||(*p.x>-.15f&&*p.x<1.15f&&*p.y>-.15f&&*p.y<1.15f);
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

// ---- What the camera can reach ---------------------------------------------------------------
// A mask is drawn only for the parts of a body the camera can see, so a character behind a wall,
// a door or a counter does not paint bars across it. The probe is the synchronous line test the
// payphones plugin uses on this build: flags 17 are the map and its objects, doors included,
// and neither peds nor vehicles, so bodies do not block each other and a car in the way does not
// hide someone in view. Option flags 1|2 let glass and see-through surfaces pass the line. A
// part is asked at the bone and at points around it, so a pole, railing edge or small prop
// crossing the bone does not hide a part that is otherwise in view. Sight.h keeps each answer a
// moment.
constexpr int sightFlags=17,sightOptions=3;
static Sights<Ped,Vector3,maxPatches> sight;
static unsigned sightLines,sightReports,sightMicros;
static bool diagUsed,debugMarks;
static bool probeLine(Ped target,Vector3 to,Entity* what,Vector3* where){
 ++sightLines;
 alignas(16) int hit[4]{};alignas(16) Vector3 pt[4]{},normal[4]{};alignas(16) Entity obj[4]{};
 static LARGE_INTEGER rate{};if(!rate.QuadPart)QueryPerformanceFrequency(&rate);
 LARGE_INTEGER clock{};QueryPerformanceCounter(&clock);auto began=clock.QuadPart;
 auto ray=SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(eye,to,sightFlags,Ped{},sightOptions);
 auto status=ray>0?SHAPETEST::GET_SHAPE_TEST_RESULT(ray,Any(hit),Any(pt),Any(normal),Any(obj),FALSE):0;
 QueryPerformanceCounter(&clock);sightMicros+=unsigned((clock.QuadPart-began)*1000000i64/rate.QuadPart);
 if(ray<=0)return !ENTITY::IS_ENTITY_OCCLUDED(target);
 bool wall=status==2&&hit[0];
 bool body=wall&&obj[0].valid()&&ENTITY::DOES_ENTITY_EXIST(obj[0])&&ENTITY::IS_ENTITY_A_PED(obj[0]);
 if(what){
  *what=wall&&!body?obj[0]:Entity{};
  if(where)*where=wall?pt[0]:to;
 }
 // A body in the way is no wall: it would mean the flags read otherwise than they do here, and
 // hiding every mask would be the worse mistake.
 return !wall||body;
}
static bool clearLine(Ped target,int part,Vector3 to){
 Entity what{};Vector3 where{};
 if(probeLine(target,to,&what,&where))return true;
 float rx=cosf(rot.z),ry=sinf(rot.z);
 static constexpr float around[4][2]={{-.16f,0.f},{.16f,0.f},{0.f,.12f},{0.f,-.12f}};
 for(auto& o:around){
  Vector3 at{to.x+rx*o[0],to.y+ry*o[0],to.z+o[1]};
  if(probeLine(target,at,nullptr,nullptr))return true;
 }
 if(sightReports<24){
  ++sightReports;const char* kind="map";
  if(what.valid()&&ENTITY::DOES_ENTITY_EXIST(what))kind=ENTITY::IS_ENTITY_AN_OBJECT(what)?"object":"entity";
  char msg[170];sprintf_s(msg,"Line23 model=%016llX part=%d hit=%s far=%.2f near=%.2f flag=%d",vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull,target),part,kind,sep(eye,to),sep(eye,where),!!ENTITY::IS_ENTITY_OCCLUDED(target));logLine(msg);
 }
 return false;
}
// Without the probe the game's own occluded flag stands in, as it always did.
static bool seen(Ped p,int part,Vector3 at){
 static bool ready=false,asked=false;
 if(!asked){asked=true;ready=nativeExists(0x5CE1AA79C886F927ull)!=FALSE;}
 return ready?sight.seen(p,part,at,GetTickCount64(),moved,clearLine):!ENTITY::IS_ENTITY_OCCLUDED(p);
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
 auto tick=GetTickCount64();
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
 bool bones=pose&&project(hip,pa)&&project(chest,pb);
 if(bones){
  cx=(*pa.x+*pb.x)*.5f;cy=(*pa.y+*pb.y)*.5f;
  width=fabsf(*pa.x-*pb.x)*.5f+1.1f*r/aspect;
  top=bottom=fabsf(*pa.y-*pb.y)*.5f+.87f*r;
 }
 float l=std::max(0.f,cx-width),t=std::max(0.f,cy-top);
 float w=std::min(1.f,cx+width)-l,h=std::min(1.f,cy+bottom)-t;
 // The player is never asked: the camera keeps its line and cuts walls away.
 int parts=Both;
 if(track){
  parts=pose?(seen(p,0,chest)?Chest:0)|(seen(p,1,hip)?Hips:0):(seen(p,0,v)?Both:0);
  if(trace&&parts!=Both)++track->hidden;
  if(!parts){++hidden;return;}
  track->focus=tick;
 }
 // The lower bar follows the body's projected feet, so pitching or yawing the camera moves the
 // covered area with the character instead of leaving the legs at the old fixed height.
 float barFloor=-1.f;
 if(mode==Bars&&(parts&Hips)){
  Vector3 floorBase=pose?hip:v;
  auto floorProbe=[&](float dx,float dy,float dz){
   Point pt;Vector3 q=floorBase;q.x+=dx;q.y+=dy;q.z+=dz;
   if(project(q,pt,true))barFloor=std::max(barFloor,*pt.y);
  };
  if(pose){
   floorProbe(0,0,-.35f);floorProbe(0,0,-.65f);floorProbe(0,0,-.95f);
   floorProbe(.20f,0,-.65f);floorProbe(-.20f,0,-.65f);floorProbe(0,.20f,-.65f);floorProbe(0,-.20f,-.65f);
  }else{
   floorProbe(0,0,-.55f);floorProbe(0,0,-.85f);floorProbe(0,0,-1.05f);
   floorProbe(.20f,0,-.55f);floorProbe(-.20f,0,-.55f);floorProbe(0,.20f,-.55f);floorProbe(0,-.20f,-.55f);
  }
  if(barFloor>=0)barFloor=std::min(1.f,barFloor+(client.bottom>client.top?5.f/(client.bottom-client.top):.005f));
 }
 float coverH=h;
 if(barFloor>t)coverH=barFloor-t;
 if(w>0&&h>0&&!visibleArea(l,t,w,coverH)){if(trace)++track->blocked;return;}
 if(w>0&&h>0){
  Mode result=renderMask(mode,cache,l,t,w,h,parts,mode==Bars?barFloor:-1.f);
  if(result!=None){++drawn;if(trace)++track->covered;}else{++waiting;if(trace)++track->waiting;}
  if(result==Blur)++blurred;
  if(diagnostic&&!diagUsed){
   diagUsed=true;Point mine{},theirs{},a{},b{};Vector3 mark=pose?chest:v;bool mineOk=project(mark,mine);
   bool nativeOk=GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(mark,Any(theirs.x),Any(theirs.y))!=FALSE;
   project(hip,a);project(chest,b);
   char msg[230];sprintf_s(msg,"Mask23 box=%.0fx%.0f px r=%.4f bones=%.4f native-mine=%.1f %.1f px ok=%d %d",w*(client.right-client.left),h*(client.bottom-client.top),r,pose?hypotf((*a.x-*b.x)*ratio,*a.y-*b.y):0.f,(*theirs.x-*mine.x)*(client.right-client.left),(*theirs.y-*mine.y)*(client.bottom-client.top),mineOk,nativeOk);logLine(msg);
  }
  // Debug=1: the mask's outline, a red line at the chest bone and a green one at the pelvis.
  if(debugMarks){
   float px=1.f/std::max<LONG>(1,client.right-client.left),py=1.f/std::max<LONG>(1,client.bottom-client.top);
   drawRect(l,t,w,py,0xFFFFFFFF);drawRect(l,t+h-py,w,py,0xFFFFFFFF);drawRect(l,t,px,h,0xFFFFFFFF);drawRect(l+w-px,t,px,h,0xFFFFFFFF);
   if(bones){drawRect(l,*pb.y-py,w,py*2,0xFF3030FF);drawRect(l,*pa.y-py,w,py*2,0x30FF30FF);}
  }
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
 auto ini=settings(); Modes config{readMode(ini),readMode(ini,L"Women",None),readMode(ini,L"Lucia",None)}; lower=readShare(ini,L"Lower",0.f); debugMarks=GetPrivateProfileIntW(L"Modesty",L"Debug",0,ini.c_str())!=0; int cycle=0; bool prev=false;
 unsigned i=0,frame=0;
 ULONGLONG msg=GetTickCount64()+3000;
 logLine("Modesty experimental 0.23 Lite loaded");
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
    logLine("Modesty 0.23 rendering suspended");
   }
   prev=held(VK_OEM_4);
   continue;
  }
  if(suppressed){
   suppressed=false;
   sampleEnabled.store(true);
   logLine("Modesty 0.23 gameplay resumed");
  }
  DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
  bool focused=pid==GetCurrentProcessId();
  if(!beginFrame()){prev=false;continue;}
  focused=GetForegroundWindow()==gameWindow;
  bool key=focused&&held(VK_OEM_4);
  static ULONGLONG report=0;
  if(now>=report){
   char buf[260];sprintf_s(buf,"Modesty 0.23 cycle=%d nearby=%u matched=%u list=%u masks=%u blurred=%u skeleton=%u waiting=%u hidden=%u lines=%u shut=%u probe=%uus",cycle,nearby,matched,(unsigned)list.size(),drawn,blurred,tracked,waiting,hidden,sightLines,sight.shut,sightMicros);
   logLine(buf);
   for(auto& t:list)if(t.dancer&&t.frames){
    sprintf_s(buf,"Modesty dancer #%u frames=%u outside=%u hidden=%u blocked=%u waiting=%u drawn=%u",t.id,t.frames,t.off,t.hidden,t.blocked,t.waiting,t.covered);logLine(buf);
    t.frames=t.off=t.hidden=t.blocked=t.waiting=t.covered=0;
   }
   report=now+10000;waiting=hidden=0;nearby=matched=drawn=blurred=backup=tracked=0;sight.shut=0;sightLines=0;sightMicros=0;sightReports=0;
  }
  if(focused&&!coverCount&&held(VK_OEM_6)){drawRect(0,0,1,1,0x101015FF);continue;}
  if(key&&!prev){cycle=(cycle+1)%4;for(auto& t:list)t.check=0;msg=now+2000;}
  prev=key;
  if(focused&&now<msg&&visibleArea(.04f,.12f,.35f,.04f))drawText(cycle==0?"Modesty 0.23 Lite INI":cycle==1?"Modesty BLUR":cycle==2?"Modesty OFF":"Modesty BARS",.04f,.12f,.025f,0xffffffff,0);
  if(cycle==2)continue;
  Modes modes=config;
  if(cycle)for(Mode* m:{&modes.special,&modes.women,&modes.lucia})if(*m!=None)*m=cycle==1?Blur:Bars;

  updateCamera();
  sight.newFrame();if(diagnostic)diagUsed=false;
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
 if(reason==DLL_PROCESS_ATTACH){plugin=m;DisableThreadLibraryCalls(m);scriptRegister(m, [](){
        // Some hosts start fibers before the native table is populated.
        // Bound the delay for hosts without this particular timer hash.
        for (int tries=0; tries<120 && !nativeExists(0x582C0998B0981713ull); ++tries)
            scriptWait(0);
        logLine("Modesty: runner preview entering run");
        run();
    });}
 if(reason==DLL_PROCESS_DETACH)scriptUnregister(m);
 return TRUE;
}
