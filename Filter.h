#include <string>
#include <cstdint>
#include <algorithm>
enum Mode {Bars,Blur,None};
static HMODULE plugin;
static std::wstring settings(){
 wchar_t path[32768]{};
 HMODULE hook=GetModuleHandleW(L"ViceHook.dll"); GetModuleFileNameW(hook?hook:plugin,path,32768);
 std::wstring file(path);
 return file.substr(0,file.find_last_of(L"\\")+1)+L"Modesty.ini";
}
static Mode readMode(const std::wstring& file,const wchar_t* key=L"State",Mode fallback=Bars){
 wchar_t s[64]{};
 GetPrivateProfileStringW(L"Modesty",key,L"",s,64,file.c_str());
 return !_wcsicmp(s,L"blur")?Blur:!_wcsicmp(s,L"none")?None:!_wcsicmp(s,L"bars")?Bars:fallback;
}
// A whole-number key read as a share: Lower=8 is .08.
static float readShare(const std::wstring& file,const wchar_t* key,float fallback){
 long value=static_cast<long>(GetPrivateProfileIntW(L"Modesty",key,LONG(fallback*100),file.c_str()));
 return std::clamp(value,0L,50L)/100.f;
}
constexpr int nx=12,ny=20;
static uint32_t smooth(const uint32_t* pixels,int x,int y){
 unsigned r=0,g=0,b=0;
 for(int j=-3;j<=3;j++)for(int i=-3;i<=3;i++){
  auto c=pixels[std::clamp(y+j,0,ny-1)*nx+std::clamp(x+i,0,nx-1)];
  unsigned k=(4-abs(i))*(4-abs(j));
  r+=k*((c>>16)&255);g+=k*((c>>8)&255);b+=k*(c&255);
 }
 return ((r>>8)<<24)|((g>>8)<<16)|((b>>8)<<8)|255u;
}
static HWND gameWindow;
static RECT client;
static RECT covers[96];
static int coverCount;
static bool beginFrame(){
 if(!IsWindow(gameWindow)){
  gameWindow=FindWindowW(L"sgaWindowClass",nullptr);
 }
 DWORD pid=0;GetWindowThreadProcessId(gameWindow,&pid);
 if(!gameWindow||pid!=GetCurrentProcessId()||!IsWindowVisible(gameWindow)||IsIconic(gameWindow))return false;
 if(!GetClientRect(gameWindow,&client))return false;
 POINT origin{};
 if(!ClientToScreen(gameWindow,&origin))return false;
 OffsetRect(&client,origin.x,origin.y);
 coverCount=0;
 HWND h=GetTopWindow(nullptr);
 for(int n=0;h&&h!=gameWindow&&n<256;n++,h=GetWindow(h,GW_HWNDNEXT)){
  RECT r{},overlap{};
  if(!IsWindowVisible(h)||IsIconic(h)||!GetWindowRect(h,&r)||!IntersectRect(&overlap,&r,&client))continue;
  wchar_t cls[64]{}; GetClassNameW(h,cls,64);
  DWORD owner=0;GetWindowThreadProcessId(h,&owner);
  if(owner==pid&&!wcscmp(cls,L"ViceHookOverlay"))continue;
  if(EqualRect(&overlap,&client)||coverCount>=96)return false;
  covers[coverCount++]=overlap;
 }
 return h==gameWindow;
}
static bool visibleArea(float l,float t,float w,float h){
 int x=client.right-client.left,y=client.bottom-client.top;
 RECT r{client.left+int(l*x)-2,client.top+int(t*y)-2,client.left+int((l+w)*x)+2,client.top+int((t+h)*y)+2};
 RECT hit{};
 for(int i=0;i<coverCount;i++)if(IntersectRect(&hit,&r,&covers[i]))return false;
 return true;
}
static uint32_t blendColor(uint32_t old,uint32_t fresh){
 uint32_t out=255;
 for(int shift:{8,16,24})out|=((((old>>shift)&255)+3*((fresh>>shift)&255)+2)/4)<<shift;
 return out;
}

#include <atomic>
struct Patch {
 uint64_t token;
 RECT area;
 ULONGLONG stale;
 bool valid;
 uint32_t colors[ny][nx];
};
constexpr int maxPatches=128;
struct CaptureJob{
 std::atomic<int> state{0};
 HWND game{};
 HMODULE module{};
 POINT pos{};
 int width{},height{},count{};
 unsigned epoch{};
 ULONGLONG started{};
 bool ok{};
 Patch patches[maxPatches]{};
};
static Patch requests[maxPatches];
static int requested=0;
static unsigned epoch=1;
static RECT captureArea(const CaptureJob& j){
 return {j.pos.x,j.pos.y,j.pos.x+j.width,j.pos.y+j.height};
}
static void extract(Patch& patch,const RECT& region,const uint32_t* data,int width,int height){
 uint32_t raw[nx*ny];unsigned lo=765,hi=0;
 auto r=patch.area;
 for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
  int u=int(((r.left-region.left)+(x+.5f)*(r.right-r.left)/nx)*width/(region.right-region.left));
  int v=int(((r.top-region.top)+(y+.5f)*(r.bottom-r.top)/ny)*height/(region.bottom-region.top));
  auto c=raw[y*nx+x]=data[std::clamp(v,0,height-1)*width+std::clamp(u,0,width-1)];
  unsigned value=((c>>16)&255)+((c>>8)&255)+(c&255);
  lo=std::min(lo,value);hi=std::max(hi,value);
 }
 patch.valid=hi-lo>3&&lo<745&&hi>6;
 if(patch.valid)for(int y=0;y<ny;y++)for(int x=0;x<nx;x++)patch.colors[y][x]=smooth(raw,x,y);
}
static CaptureJob job;
static std::atomic<bool> sampleEnabled{true};
static bool capture(CaptureJob& j){
 HWND game=j.game;POINT pos=j.pos;
 if(!IsWindowVisible(game)||IsIconic(game))return false;
 RECT area=captureArea(j);
 HWND win=GetTopWindow(nullptr);
 for(int k=0;win&&win!=game&&k<256;k++,win=GetWindow(win,GW_HWNDNEXT)){
  RECT r{},hit{};
  if(!IsWindowVisible(win)||IsIconic(win)||!GetWindowRect(win,&r)||!IntersectRect(&hit,&area,&r))continue;
  DWORD pid=0;GetWindowThreadProcessId(win,&pid);
  wchar_t cls[64]{};GetClassNameW(win,cls,64);
  if(pid!=GetCurrentProcessId()||wcscmp(cls,L"ViceHookOverlay"))return false;
 }
 if(win!=game)return false;
 HDC src=GetDC(nullptr);
 if(!src)return false;
 HDC dst=CreateCompatibleDC(src);
 BITMAPINFO info{};
 auto& bi=info.bmiHeader;
 int sw=std::min(j.width,576),sh=std::min(j.height,324);
 bi.biSize=sizeof(bi);bi.biWidth=sw;bi.biHeight=-sh;bi.biPlanes=1;bi.biBitCount=32;
 void* data=nullptr;
 HBITMAP bmp=CreateDIBSection(src,&info,DIB_RGB_COLORS,&data,nullptr,0);
 HGDIOBJ old=dst&&bmp?SelectObject(dst,bmp):nullptr;
 bool ok=false;
 if(old&&data){
  SetStretchBltMode(dst,HALFTONE);SetBrushOrgEx(dst,0,0,nullptr);
  ok=sampleEnabled.load()&&StretchBlt(dst,0,0,sw,sh,src,pos.x,pos.y,j.width,j.height,SRCCOPY)&&GdiFlush();
  auto pixels=static_cast<uint32_t*>(data);
  if(ok)for(int i=0;i<j.count;i++)extract(j.patches[i],area,pixels,sw,sh);
 }
 if(old)SelectObject(dst,old);
 if(bmp)DeleteObject(bmp);
 if(dst)DeleteDC(dst);
 ReleaseDC(nullptr,src);
 return ok;
}
static void CALLBACK collect(PTP_CALLBACK_INSTANCE cb,void*){
 FreeLibraryWhenCallbackReturns(cb,job.module);
 job.ok=sampleEnabled.load()&&capture(job)&&sampleEnabled.load();
 job.state.store(2,std::memory_order_release);
}
static void startSamples(){
 requested=0;
}
// One screen read serves many masks. The stalest mask anchors it and neighbours join until
// the read would exceed a quarter of the window, so a crowd takes turns instead of starving.
static RECT selectSamples(){
 unsigned order[maxPatches];int count=0;
 for(int i=0;i<requested;i++){
  bool blocked=false;
  for(int k=0;k<coverCount;k++){RECT hit{};if(IntersectRect(&hit,&requests[i].area,&covers[k]))blocked=true;}
  if(!blocked)order[count++]=i;
 }
 std::sort(order,order+count,[](unsigned a,unsigned b){return requests[a].stale>requests[b].stale;});
 RECT region{};job.count=0;
 long budget=std::min<long>(long(client.right-client.left)*(client.bottom-client.top)/4,921600);
 auto size=[](const RECT& r){return long(std::max<LONG>(0,r.right-r.left))*std::max<LONG>(0,r.bottom-r.top);};
 for(int n=0;n<count;n++){
  int pick=n;
  if(n){
   pick=-1;long best=0;
   for(int m=n;m<count;m++){RECT u{};UnionRect(&u,&region,&requests[order[m]].area);long a=size(u);if(a<=budget&&(pick<0||a<best)){best=a;pick=m;}}
   if(pick<0)break;
  }
  auto& req=requests[order[pick]];auto& dst=job.patches[job.count++];
  dst.token=req.token;dst.area=req.area;dst.valid=false;
  UnionRect(&region,&region,&req.area);
  std::swap(order[n],order[pick]);
 }
 return region;
}
static void finishSamples(){
 static ULONGLONG next=0;
 auto now=GetTickCount64();
 // Only release the finished read here: every mask this frame has now had its copy.
 if(job.state.load()==2)job.state.store(0);
 if(!requested||job.state.load()!=0||now<next||!sampleEnabled.load())return;
 RECT region=selectSamples();
 if(!job.count||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&job),&job.module))return;
 job.started=now;job.epoch=epoch;job.game=gameWindow;job.pos={region.left,region.top};
 job.width=region.right-region.left;job.height=region.bottom-region.top;
 next=now+110;job.state.store(1);
 if(!TrySubmitThreadpoolCallback(collect,nullptr,nullptr)){job.state.store(0);FreeLibrary(job.module);}
}
struct Sample{ULONGLONG attempted=0;int boneA=-1,boneB=-1; ULONGLONG retry=0;uint64_t token=0;float radius=0; ULONGLONG last=0;uint32_t colors[ny][nx]{}; ULONGLONG time=0;};
static bool blurArea(Sample& cache,float l,float t,float w,float h){
 HWND game=gameWindow;
 DWORD pid=0;GetWindowThreadProcessId(game,&pid);
 RECT rc{};
 if(pid!=GetCurrentProcessId()||!GetClientRect(game,&rc)||rc.right*w<3||rc.bottom*h<4)return false;
 auto& grid=cache.colors;
 auto paint=[&](){
   int stride=w*rc.right>165?1:w*rc.right>70?2:4;
   int cols=nx/stride,rows=ny/stride;
   for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
    auto color=grid[j*stride+stride/2][i*stride+stride/2];
    drawRect(l+i*w/cols,t+j*h/rows,std::min(w/cols+1.f/rc.right,w-i*w/cols),std::min(h/rows+1.f/rc.bottom,h-j*h/rows),color);
   }
 };
 auto now=GetTickCount64();
 auto reuse=[&](){if(!cache.time||now-cache.time>2500)return false;paint();return true;};
 static uint64_t sequence=0;
 if(!cache.token)cache.token=++sequence;
 if(job.state.load(std::memory_order_acquire)==2&&job.ok&&job.epoch==epoch&&now-job.started<500){
  for(int i=0;i<job.count;i++){
   const auto& p=job.patches[i];if(p.token!=cache.token||!p.valid)continue;
   bool mix=cache.time&&now-cache.time<500;
   for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
    auto c=p.colors[y][x];grid[y][x]=mix?blendColor(grid[y][x],c):c;
   }
   cache.time=now;break;
  }
 }
 if(requested<maxPatches&&(!cache.time||now-cache.time>=100)){
  auto& req=requests[requested++];req.token=cache.token;req.stale=cache.time?now-cache.time:UINT64_MAX;
  req.area={client.left+int(l*rc.right),client.top+int(t*rc.bottom),client.left+int((l+w)*rc.right),client.top+int((t+h)*rc.bottom)};
 }
 return reuse();
}
struct Modes {
 Mode special,women,lucia;
 Mode choose(uint64_t model,bool female,bool specialModel)const{
  if(model==0x6B13B6B43F959856ull||model==0xFBF1DAE41545B75Dull)return female?lucia:None;
  return specialModel?special:female?women:None;
 }
};
// Which bars the camera has a line to; Both when it has not been asked.
constexpr int Chest=1,Hips=2,Both=Chest|Hips;
// How much further each bar reaches down, as a share of the mask: Modesty.ini's Lower.
static float lower;
// Where the bars sit in the mask, from its top. The chest bar reaches to below the bust and the
// hips bar from the waist to well below the crotch, leaving a strip of waist between them. The
// body ends lower than the bones the mask is placed from, most of all when it leans towards the
// camera, and never by under four pixels.
constexpr float chestTop=.12f,chestBottom=.58f,hipsTop=.60f,hipsBottom=.92f;
static Mode renderMask(Mode mode, Sample& cache,float l,float t,float w,float h,int parts=Both,float barFloor=-1.f){
 if(mode==Blur)return blurArea(cache,l,t,w,h)?Blur:None;
 if(mode==Bars){
  if(!parts)return None;
  LONG pixels=client.bottom-client.top;
  float reach=std::max(pixels>0?4.f/pixels:0.f,lower*h);
  if(parts&Chest)drawRect(l,t+h*chestTop,w,h*(chestBottom-chestTop)+reach,0x101015FF);
  if(parts&Hips){
   float bottom=t+h*hipsBottom+reach;
   if(barFloor>bottom)bottom=std::min(1.f,barFloor);
   drawRect(l,t+h*hipsTop,w,bottom-(t+h*hipsTop),0x101015FF);
  }
 }
 return mode;
}
