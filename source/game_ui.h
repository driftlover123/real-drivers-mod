#pragma once
#include "keys.h"
#include "input_layers.h"
#include "scene_camera.h"
// The driving camera is not an input-ownership signal. A shop can already
// have frozen the car before it has taken over the screen.
namespace gameUi {
constexpr Id gameplay=0xB7CB1BED799F158EULL,frozen=0xA848BFF0F7C2B682ULL,
 fadeOut=0x184772FFFD0C6410ULL,black=0x20D007B80AB8D37FULL,fadeIn=0x005D10DBF313339CULL,
 timer=0x582C0998B0981713ULL;
enum Reason : unsigned { Pause=1,Owner=2,Phone=4,Fade=8,Frozen=16,OtherView=32,StoppedClock=64,Cinema=128,Held=256,ScriptCam=512,ShopMenu=1024,Scene=2048 };
// Signs that only a shop or a similar place leaves behind while sitting in a vehicle.
constexpr unsigned shopSigns=OtherView|Frozen|ScriptCam|ShopMenu;
struct Gate {
 ULONGLONG resumeAt=0,lastAdvance=0;
 U clock=0;
 bool waiting=false,shop=false;
 ULONGLONG movingSince=0,walkingSince=0;
 // Loading a game shows the same signs as a shop. A shop counts only after the
 // player had control once.
 bool played=false;
 // Shop submenus can restore gameplay view indefinitely while parked.
 // The first person view hides the camera of a shop from the natives. While
 // driving the game keeps no scripted camera of its own, in a shop it does, also
 // in its submenus. Only counts at rest and after a moment, our own camera needs a
 // few frames to go.
 ULONGLONG camSince=0;
 bool foreign(ULONGLONG now,int cams,bool ours,float speed){
  if(cams<=int(ours)||!(fabsf(speed)<1.f))camSince=0;
  else if(!camSince)camSince=now;
  return camSince&&now-camSince>=300;
 }
 // The menu layer of the shop, at rest and after a moment like the camera above.
 ULONGLONG menuSince=0;
 bool menu(ULONGLONG now,bool shown,float speed){
  if(!shown||!(fabsf(speed)<1.f))menuSince=0;
  else if(!menuSince)menuSince=now;
  return menuSince&&now-menuSince>=100;
 }
 // A teleport of a trainer freezes the car for a moment as well, but no camera follows and the
 // car stands somewhere else afterwards. Waiting until it drives would never end with a wheel,
 // because the wheel does not drive the car meanwhile. A shop that takes the camera later on
 // still counts, see parked. Returns true once, when a teleport is over.
 float spot[3]={};bool known=false,viewed=false;
 ULONGLONG viewSince=0,quietSince=0;
 bool teleport(ULONGLONG now,unsigned why,bool inCar,const float* at){
  if(!inCar||!std::isfinite(at[0]+at[1]+at[2])){known=viewed=false;viewSince=quietSince=0;return false;}
  if(!shop&&!why){for(int i=0;i<3;++i)spot[i]=at[i];known=true;viewed=false;viewSince=quietSince=0;return false;}
  // Our own camera needs a few frames to go, that is no shop.
  if(!(why&(OtherView|ScriptCam|ShopMenu)))viewSince=0;
  else if(!viewSince)viewSince=now;
  else if(now-viewSince>=600)viewed=true;
  const float x=at[0]-spot[0],y=at[1]-spot[1],z=at[2]-spot[2];
  if(why||!shop||viewed||!known||x*x+y*y+z*z<400){quietSince=0;return false;}
  if(!quietSince)quietSince=now;
  if(now-quietSince<500)return false;
  shop=known=false;movingSince=quietSince=0;return true;
 }
 // A cutscene freezes the car and takes the camera like a shop. It must not leave the shop lock
 // behind, a wheel could never end it: the lock waits for a drive and the wheel does not drive.
 ULONGLONG sceneAt=0,shopAt=0;
 bool parked(ULONGLONG now,unsigned why,bool inCar,float speed){
  if(why&Scene){
   sceneAt=now;
   if(shop&&now-shopAt<1000)shop=false; // the first signs of the scene itself
  }
  const bool scene=sceneAt&&now-sceneAt<1500;
  if(inCar&&(why&shopSigns)&&!(why&Fade)&&played&&!scene){if(!shop)shopAt=now;shop=true;}
  // On foot with full control: whatever held the last car is over.
  if(inCar||why)walkingSince=0;
  else if(!walkingSince)walkingSince=now;
  else if(now-walkingSince>=1000)shop=false;
  if(!shop)return false;
  if(why||!inCar||!(speed>1.f&&speed<200.f))movingSince=0;
  else if(!movingSince)movingSince=now;
  else if(now-movingSince>=250){shop=false;movingSince=0;}
  return shop&&inCar;
 }
 bool update(ULONGLONG now,unsigned why,bool heldButton){
  if(why){resumeAt=now+400;waiting=true;}
  if(waiting&&now>=resumeAt&&!heldButton)waiting=false;
  if(!waiting)played=true;
  return waiting;
 }
 bool paused(ULONGLONG now,U time){
  if(!lastAdvance||time!=clock||now<lastAdvance)lastAdvance=now;
  clock=time;
  return now-lastAdvance>=120;
 }
};
inline Gate gate;
// The phone while sitting in a vehicle. A call must not take the physics, the gearbox or the
// wheel away. It ends a moment after
// the phone, and not before the button that closed it is up again.
struct Call {
 bool on=false;
 ULONGLONG last=0;
 bool step(ULONGLONG now,bool open,bool seated,bool pressed){
  if(!seated)return on=false;
  if(open){on=true;last=now;}
  else if(on&&now-last>=400&&!pressed)on=false;
  return on;
 }
};
inline Call call;
inline bool phoneOnly=false; // nothing but the phone holds the mod back
inline bool flag(Id id){return nativeExists(id)&&invoke<BOOL>(id)!=FALSE;}
inline bool blocked(bool focus,const VhPad& input){
 phoneOnly=false;
 if(!focus){call.on=false;gate.movingSince=gate.lastAdvance=0;return false;}
 if(getGameVersion()!=1794606036U)return false;
 auto now=GetTickCount64();
 unsigned why=0;
 const bool phone=compat::phoneOpen()!=FALSE,escKey=(keys::state(VK_ESCAPE)&0x8000)!=0;
 const bool wasCall=call.on;
 const bool seated=nativeExists(player)&&nativeExists(car)&&nativeExists(exists)&&vehicle().valid();
 call.step(now,phone,seated,escKey||(input.buttons&~XINPUT_GAMEPAD_START));
 if(wasCall!=call.on)logLine(call.on?"[RealDriversMod] Phone in use, physics and gearbox go on":"[RealDriversMod] Phone closed");
 // Back and Escape leave the phone, not the drive.
 if((input.buttons&XINPUT_GAMEPAD_START)||(binds::capture<0&&(input.buttons&XINPUT_GAMEPAD_BACK)&&!call.on)||
    (binds::capture<0&&escKey&&!call.on))why|=Pause;
 char owner[96]{};
 if(compat::inputOwner(owner,sizeof owner)>0)why|=Owner;
 if(phone&&!call.on)why|=Phone;
 if(flag(fadeOut)||flag(black)||flag(fadeIn))why|=Fade;
 if(nativeExists(timer)&&gate.paused(now,invoke<U>(timer)))why|=StoppedClock;
 if(flag(chase::cinema)&&!(fpv::signs&fpv::Interior))why|=Cinema;
 // A cutscene, by its control layer or by the camera director of animated scenes.
 const unsigned sceneCams=sceneCam::read(uintptr_t(getGameBase()));
 const bool sceneMenu=layers::read(uintptr_t(getGameBase())).has(layers::sceneLayer);
 if(sceneCams||sceneMenu)why|=Scene;
 {
  static unsigned before=0;static int lines=0;
  const unsigned is=sceneCams|(sceneMenu?8u:0u);
  if(is!=before&&lines<200){
   ++lines;char msg[100];sprintf_s(msg,"[RealDriversMod] Cutscene cameras=%u layer=%d",sceneCams,int(sceneMenu));logLine(msg);
  }
  before=is;
 }
 // Never call a displaced ATP camera a permanent failure. The shop owns its view.
 if(chase::handle>=0){
  if(!chase::ownsView())why|=OtherView;
 }else if(!fpv::on()&&nativeExists(gameplay)&&!invoke<BOOL>(gameplay))why|=OtherView;
 if(nativeExists(player)&&nativeExists(car)&&nativeExists(exists)){
  Entity v=vehicle();
  if(v.valid()&&nativeExists(frozen)&&invoke<BOOL>(frozen,v))why|=Frozen;
  float speed=v.valid()&&nativeExists(manual::speedId)?invoke<float>(manual::speedId,v):0;
  // Our camera request must not outlive our camera.
  const Entity who=v.valid()?v:invoke<Entity>(player);
  const float moving=who.valid()&&nativeExists(manual::speedId)?invoke<float>(manual::speedId,who):0;
  chase::settle(now,nativeExists(gameplay)&&invoke<BOOL>(gameplay)!=FALSE,moving>.5f&&!(why&~OtherView),!v.valid());
  if(gate.foreign(now,v.valid()?chase::threads().cams:0,chase::handle>=0,speed))why|=ScriptCam;
  if(gate.menu(now,v.valid()&&layers::read(uintptr_t(getGameBase())).has(layers::shopLayer),speed))why|=ShopMenu;
  Vector3 at{};if(v.valid()&&nativeExists(chase::coords))at=invoke<Vector3>(chase::coords,v,FALSE);
  const float spot[3]={at.x,at.y,at.z};
  if(gate.teleport(now,why,v.valid()&&nativeExists(chase::coords),spot)){
   manual::teleported=true;logLine("[RealDriversMod] Teleport of the car is over");
  }
  if(gate.parked(now,why,v.valid(),speed))why|=Held;
 }
 // Every change of the signs at rest, so that the log shows how a shop looked to the mod.
 {
  static unsigned lastWhy=0;static int lastCams=0,lines=0;static bool lastShop=false;
  Entity v=nativeExists(player)&&nativeExists(car)&&nativeExists(exists)?vehicle():Entity{};
  const int cams=v.valid()?chase::threads().cams:0;
  // The menus the game shows on top of driving, by the names of their control layers.
  static layers::Active lastLayers;static int layerLines=0;
  const auto shownLayers=v.valid()?layers::read(uintptr_t(getGameBase())):lastLayers;
  if(!(shownLayers==lastLayers)&&layerLines<200){
   ++layerLines;lastLayers=shownLayers;
   char msg[220];int n=sprintf_s(msg,"[RealDriversMod] Game menus count=%d",shownLayers.count);
   for(int i=0;i<shownLayers.count;++i)n+=sprintf_s(msg+n,sizeof msg-n," %08X",shownLayers.name[i]);
   logLine(msg);
  }
  if(v.valid()&&lines<400&&(why!=lastWhy||cams!=lastCams||gate.shop!=lastShop)){
   ++lines;lastWhy=why;lastCams=cams;lastShop=gate.shop;
   const float speed=nativeExists(manual::speedId)?invoke<float>(manual::speedId,v):0;
   char msg[190];sprintf_s(msg,"[RealDriversMod] View signs=%u cams=%d ours=%d shop=%d firstPerson=%u speed=%.1f played=%d",
    why,cams,int(chase::handle>=0),int(gate.shop),fpv::signs,speed,int(gate.played));logLine(msg);
  }
 }
 phoneOnly=phone&&!(why&~Phone);
 bool previous=gate.waiting;
 bool heldButton=(input.buttons&(binds::button(binds::PadToggle)|binds::button(binds::PadDown)|
  binds::button(binds::PadUp)|binds::button(binds::PadClutch)|XINPUT_GAMEPAD_DPAD_DOWN))!=0;
 bool result=gate.update(now,why,heldButton);
 if(result!=previous){
  char msg[150];
  sprintf_s(msg,"[RealDriversMod] Game UI %s flags=%u",result?"taking control":"released",why);
  logLine(msg);
 }
 return result;
}
}
