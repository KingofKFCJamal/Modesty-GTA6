#pragma once
// Read-only UI state for the Xbox 1.0.2.1 layout identified by ViceHook.
// VODKA mouselook HUD table layout. No offsets used on other builds.
template<class T> static T hudValue(uintptr_t address){
 return *reinterpret_cast<const volatile T*>(address);
}
static bool componentVisible(uintptr_t base,uintptr_t table,int count,uint32_t key){
 int lo=0,hi=count;
 while(lo<hi){
  int mid=lo+(hi-lo)/2;
  auto entry=table+mid*16;
  auto id=hudValue<uint32_t>(entry);
  if(id<key){lo=mid+1;continue;}
  if(id>key){hi=mid;continue;}
  auto component=hudValue<uintptr_t>(entry+8);
  if(!component)return false;
  auto methods=hudValue<uintptr_t>(component);
  if(!methods||hudValue<uintptr_t>(methods+0x28)!=base+0x04df8430)return false;
  if(hudValue<uint8_t>(component+0x3a)!=2||hudValue<uint16_t>(component+0x38)!=0)return false;
  auto flags=hudValue<uint32_t>(component+0x34);
  return (flags&2)!=0||(flags&1)==0;
 }
 return false;
}
static bool menuVisible(uint32_t build,uintptr_t base){
 if(build!=1794606036u||!base)return false;
 __try{
  if(hudValue<uint8_t>(base+0x09848c01)||hudValue<uint8_t>(base+0x0abbe2e0)||
     hudValue<uint8_t>(base+0x0abbe2e1)||hudValue<uint8_t>(base+0x07446278))return true;
  auto manager=hudValue<uintptr_t>(base+0x0999abd8);
  if(!manager)return false;
  auto table=hudValue<uintptr_t>(manager+0x20);
  auto count=hudValue<uint16_t>(manager+0x28);
  if(!table||!count||count>4096)return false;
  return componentVisible(base,table,count,0x01c46ad2u) || // pause_menu
         componentVisible(base,table,count,0x8646b488u);   // map
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static bool hudCanDraw() {
    static int lastGameTime = 0;
    static uint64_t lastAdvanceAt = 0;
    const uint64_t now = GetTickCount64();
    const int gameTime = MISC::GET_GAME_TIMER();
    if (!lastAdvanceAt || gameTime != lastGameTime) {
        lastGameTime = gameTime;
        lastAdvanceAt = now;
    }
    if (now - lastAdvanceAt > 150 || (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) return false;
    return CAM::IS_SCREEN_FADED_IN() != FALSE;
}
struct HudVisibility {
 ULONGLONG hideUntil=0;
 bool visible(ULONGLONG now,bool opening,bool inMenu,float frameTime){
  // Submit an empty frame before a pause can suspend the script.
  if(opening||inMenu||frameTime<=0.f)hideUntil=now+240;
  return now>=hideUntil;
 }
 bool gameplay(){
  VhPad pad{};
  bool opening=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0||(getPadState(&pad)&&(pad.buttons&0x0030)!=0);
  bool ready=hudCanDraw();
  return visible(GetTickCount64(),opening,menuVisible(getGameVersion(),
    reinterpret_cast<uintptr_t>(getGameBase())),MISC::GET_FRAME_TIME()) && ready;
 }
};

