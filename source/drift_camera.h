#pragma once
#include "keys.h"
#include <Xinput.h>
#include <chrono>
#include "camera_bridge.h"
#include "camera_claim.h"
// ViceHook camera lifecycle and aligned LOS buffers informed by Kerosene
// freecam.cpp and engine_vicehook.cpp (MIT, see Kerosene-LICENSE.txt).
namespace chase {
// Drift chase cam: follows the car like any chase camera, but looks along the
// direction of travel instead of the nose. Stick and mouse orbit around the car.
constexpr Id create=0x15B993B9A8320786ULL,destroy=0x2802AEBAB1981F49ULL,
 activate=0x9EC7FF3778D6A435ULL,render=0x1B6BD1B0CCD7EE98ULL,
 visible=0x3AC92C60BBEA0759ULL,existsCam=0x89B028FBEAC52BA8ULL,
 position=0x611B6219061182BEULL,
 fov=0x77262BD6D89991A6ULL,coords=0x6C660BB25792A0F9ULL,
 aim=0x46F61F889670BA90ULL,cinema=0xCE552407408387F8ULL,
 probe=0x5CE1AA79C886F927ULL,resultId=0xAEF704E212175383ULL;
constexpr U hash(const char* key){
 U h=0;
 while(*key){h+=U(*key++);h+=h<<10;h^=h>>6;}
 h+=h<<3;h^=h>>11;return h+(h<<15);
}
inline float noseOffset(float travel,float nose,float gain){
 float d=remainderf(nose-travel,6.28318530718f);
 float a=fabsf(d);
 return gain*copysignf(std::max(0.f,std::min(a,3.14159265359f-a)),d);
}
struct Direction {
 float heading=0,pitch=0,dt=0,arm=1,aim=0,slope=0,yaw=0,tilt=0;
 bool moving=false;
 float lastLimit=1;
 double stamp=0;
 bool update(double now,Vector3 velocity,Vector3 nose={}){
  float speed=hypotf(velocity.x,velocity.y);
  float length=hypotf(nose.x,nose.y);
  bool validNose=length>.1f&&length<1.1f&&std::isfinite(nose.z);
  bool validSpeed=speed<150.f&&std::isfinite(velocity.z);
  // Hysteresis gates the direction sample only. Never release the camera at rest.
  moving=validSpeed&&speed>=(moving?.55f:1.2f);
  float angle=heading;slope=pitch;
  if(moving){
   angle=atan2f(velocity.y,velocity.x);
   if(validNose)angle+=noseOffset(angle,atan2f(nose.y,nose.x),cameraNose*.01f);
   slope=std::clamp(atan2f(velocity.z,speed),-.92f,.92f);
  }else if(!stamp){
   if(!validNose)return false;
   angle=atan2f(nose.y,nose.x);
   slope=std::clamp(atan2f(nose.z,length),-.92f,.92f);
  }
  aim=angle;
  if(!stamp||now<stamp){
   heading=angle;pitch=slope;dt=0;
  }else{
   // Long enough for two missed frames, otherwise the view falls behind.
   dt=std::min(.001f*float(now-stamp),.075f);
   bridge::advance(heading,pitch,angle,slope,dt,cameraFollow*.01f);
  }
  stamp=now;return true;
 }
 Vector3 offset(Vector3 p,float distance,float height)const{
  float t=bridge::tilted(pitch,tilt),h=heading+yaw;
  float run=distance*cosf(t)-height*sinf(t);
  return {p.x+cosf(h)*run,p.y+sinf(h)*run,p.z+distance*sinf(t)+height*cosf(t)};
 }
 Vector3 shorten(Vector3 from,Vector3 eye,float available){
  float limit=std::clamp(available,.04f,1.f);
  // Ignore a one-frame obstruction. Bound both zoom rates, including after a hitch.
  float target=std::max(limit,lastLimit);
  lastLimit=limit;
  float change=(target-arm)*(-expm1f(-dt/(target<arm?.075f:.32f)));
  arm+=std::clamp(change,-dt*2.7f,dt*1.35f);
  return {from.x+(eye.x-from.x)*arm,from.y+(eye.y-from.y)*arm,from.z+(eye.z-from.z)*arm};
 }
};
inline float clearance(Vector3 from,Vector3 to,Vector3 hit){
 float full=std::hypot(to.x-from.x,to.y-from.y,to.z-from.z);
 float dist=std::hypot(hit.x-from.x,hit.y-from.y,hit.z-from.z);
 return full>.1f&&std::isfinite(dist)?std::clamp((dist-.30f)/full,0.f,1.f):0.f;
}
constexpr Id attach=0x904F5A6D023F2080ULL;
inline Direction travel;
inline Vector3 prevEye{};
// Menu values in metres.
inline bridge::Rig rig(){return {cameraDistance*.01f,cameraHeight*.01f,cameraAim*.01f,cameraFollow*.01f};}
inline bool changed(Vector3 a,Vector3 b){
 return fabsf(a.x-b.x)>.0001f||fabsf(a.y-b.y)>.0001f||fabsf(a.z-b.z)>.0001f;
}
inline Vector3 world(Vector3 p,Vector3 offset){
 return {p.x+offset.x,p.y+offset.y,p.z+offset.z};
}
// Kerosene detects radians on build 1794606036. Forward is +Y at yaw zero.
inline Vector3 rotation(Vector3 eye,Vector3 target){
 float x=target.x-eye.x,y=target.y-eye.y;
 return {atan2f(target.z-eye.z,hypotf(x,y)),0.f,atan2f(-x,y)};
}
// Only without the engine binding. Use game time, never wall time. Do not integrate across frames.
struct DirectSamples {
 Vector3 previous{},lastOrigin{},lastRender{};
 U frame=0,frames=0,gaps=0,duplicates=0,stalls=0,bridges=0,renderHolds=0;
 bool reliable=false,haveRender=false;
 static float distance(Vector3 a,Vector3 b){
  return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
 }
 Vector3 sample(Vector3 p,Vector3 v,float seconds,U tick,bool clear){
  U step=tick-frame;
  if(frames&&step==0){++duplicates;return changed(p,previous)?p:lastOrigin;}
  if(frames&&step>1)++gaps;
  float moved=distance(p,previous);
  float speed=std::hypot(v.x,v.y,v.z);
  bool valid=frames&&step==1&&seconds>.001f&&seconds<=.05f&&speed>3.f&&speed<150.f;
  Vector3 out=p;
  if(valid){
   float expected=speed*seconds;
   Vector3 predicted=world(previous,{v.x*seconds,v.y*seconds,v.z*seconds});
   if(moved<.1f*expected){
    ++stalls;
    if(reliable&&clear&&expected<=1.5f){
     out=predicted;
     ++bridges;
    }
   }
   reliable=distance(p,predicted)<.35f*expected;
  }else reliable=false;
  previous=p;lastOrigin=out;frame=tick;++frames;
  return out;
 }
 void observe(Vector3 rendered,bool movingFast){
  if(haveRender&&movingFast&&distance(rendered,lastRender)<.001f)++renderHolds;
  lastRender=rendered;haveRender=true;
 }
};
inline DirectSamples samples;
constexpr Id frameCount=0x030EFF3E882056A7ULL,frameTime=0xEB31C3C7A18DFDD6ULL,
 renderedPosition=0x13D4BE90ACAD1FDAULL;
inline bool canSample=false,canObserve=false;
constexpr Id setRotation=0xF52878E69C20597EULL;
inline int handle=-1,runningFov=0;
inline Entity owner{};
inline uint64_t created=0,waitUntil=0;
inline bool failed=false;
inline bool smooth=false;
inline volatile short* cutFlags=nullptr;
inline unsigned cutsCleared=0;
inline claim::Claim asked;
inline claim::List threads(){return claim::read(uintptr_t(getGameBase()));}
// Takes back our request only. Other threads keep their camera.
inline void withdraw(const char* why){
 const auto before=threads();
 invoke<void>(render,FALSE,FALSE,0,TRUE,FALSE,0);
 const auto after=threads();
 if(after.count<0)asked.held=false;else asked.check(after);
 char msg[170];
 sprintf_s(msg,"[RealDriversMod] Camera request withdrawn (%s) threads=%d->%d cams=%d ours=%u left=%d",why,before.count,after.count,after.cams,asked.mine,int(asked.held));
 logLine(msg);
}
// Runs in every tick without our camera. free: the player moves on his own and the
// game shows no fade. onFoot: he does it on foot.
inline void settle(ULONGLONG now,bool gameView,bool free,bool onFoot){
 static ULONGLONG since=0,freeSince=0;static bool looked=false;
 if(!since)since=now;
 if(!free)freeSince=0;else if(!freeSince)freeSince=now;
 const bool settled=freeSince&&now-freeSince>=1000;
 // A request that an earlier load of the mod left behind.
 if(!looked){
  if(gameView&&!asked.held&&settled)looked=true;
  else if(now-since>120000)looked=true;
  else if(!gameView&&settled&&handle<0&&threads().count>0){looked=true;withdraw("after loading");return;}
 }
 if(!asked.held||handle>=0)return;
 const auto l=threads();
 asked.check(l);
 static ULONGLONG retryAt=0;
 if(asked.drop(l,settled&&onFoot)&&now>=retryAt){retryAt=now+2000;withdraw("later");}
}
inline void stop(bool yielding=false){
 if(samples.frames){
  char msg[240];
  sprintf_s(msg,"[RealDriversMod] Chase cam frames=%u gaps=%u duplicate=%u stale=%u bridged=%u renderedHolds=%u bound=%d",
    samples.frames,samples.gaps,samples.duplicates,samples.stalls,samples.bridges,samples.renderHolds,int(smooth));
  logLine(msg);
 }
 if(cutsCleared){
  char msg[80];
  sprintf_s(msg,"[RealDriversMod] Camera cuts cleared=%u",cutsCleared);
  logLine(msg);
 }
 if(unsigned n=bridge::updates.exchange(0)){
  char msg[180];
  sprintf_s(msg,"[RealDriversMod] Camera updates=%u filled=%u mismatch=%u uneven=%u offbeat=%u",n,bridge::filled.exchange(0),bridge::mismatches.exchange(0),bridge::uneven.exchange(0),bridge::offbeat.exchange(0));
  logLine(msg);
 }
 bridge::clear();
 cutsCleared=0;cutFlags=nullptr;smooth=false;
 samples={};travel={};owner={};runningFov=0;
 if(handle<0)return;
 int h=handle;handle=-1;
 bool validCam=invoke<BOOL>(existsCam,h)!=FALSE;
 if((validCam&&invoke<BOOL>(visible,h))||(!yielding&&(!validCam||GetTickCount64()-created<400)))
  withdraw("own camera");
 else if(asked.held){
  // Another camera is on screen, a shop for example. Its thread has its own entry.
  const auto l=threads();
  asked.check(l);
  if(asked.drop(l,false))withdraw("other camera");
 }
 if(!validCam)return;
 invoke<void>(activate,h,FALSE);invoke<void>(destroy,h,FALSE);
}
inline bool ownsView(){
 return handle>=0&&invoke<BOOL>(existsCam,handle)&&(GetTickCount64()-created<400||invoke<BOOL>(visible,handle));
}
inline void fail(){
 // Keep the menu value, it is saved. Changing the switch tries again.
 stop();failed=true;
 logLine("[RealDriversMod] Drift chase cam unavailable, using game camera");
}
inline float clearView(Entity v,Vector3 from,Vector3 to){
 int h=invoke<int>(probe,from,to,-1,v,7);
 if(h<=0)return travel.arm;
 alignas(16) uint64_t hit[2]{},end[2]{},normal[2]{},entity[2]{};
 auto status=invoke<int>(resultId,h,hit+0,end+0,normal+0,entity+0,FALSE);
 if(status!=2)return travel.arm;
 if(!(hit[0]&255))return 1.f;
 Vector3 point{};memcpy(&point,end,sizeof(point));
 return clearance(from,to,point);
}
// ATTACH_CAM_TO_ENTITY (game+0x322b840) and POINT_CAM_AT_ENTITY mark a camera cut
// in the flags at +0xc4 (4 = position, 8 = rotation) whenever the offset moves by
// more than 1e-6 m. A drifting camera does that every frame. SET_CAM_COORD and
// SET_CAM_ROT with FALSE do not. Clear only the marks our own update has added.
constexpr int camLookup=0x1b3a9e0,camOffset=0x322b840,camFlags=0xc4;
constexpr unsigned short cutBits=0xc;
inline bool cutLayout(uintptr_t base){
 if(!base)return false;
 __try{
  return !memcmp((void*)(base+camLookup),"\x85\xc9\x78\x2f\x48\x8b\x15\x05\x88\xf2\x07\x89\xc8\xc1\xe8\x08",16)&&
   !memcmp((void*)(base+camLookup+0x4d),"\x0f\xaf\x42\x08\x48\x03\x02\xc3",8)&&
   !memcmp((void*)(base+camOffset),"\x48\x83\xb9\x58\x02\x00\x00\x00\x74\x66",10)&&
   !memcmp((void*)(base+camOffset+0x48),"\x8b\x81\xc4\x00\x00\x00\x41\x89\xc0\x41\x83\xc8\x04\x66\x44\x89\x81\xc4\x00\x00\x00",21);
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// The camera pool can move, so resolve the handle again on every update.
inline volatile short* findCutFlags(uintptr_t base,int cam){
 __try{
  auto p=reinterpret_cast<uintptr_t(*)(int)>(base+camLookup)(cam);
  return p>=65536&&p<0x800000000000ULL&&!(p&7)?reinterpret_cast<volatile short*>(p+camFlags):nullptr;
 }__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
inline short readCuts(){return cutFlags?short(*cutFlags&cutBits):short(0);}
inline void keepCuts(short before){
 if(!cutFlags)return;
 short added=short(*cutFlags&cutBits&~before);
 if(added){InterlockedAnd16(cutFlags,short(~added));++cutsCleared;}
}
// Let the engine translate the camera with the car at render time.
// Keep aim independent of vehicle yaw and of the sampled world position.
inline void boundPose(Entity v,Vector3 eye,Vector3 target,bool start){
 short before=readCuts();
 bool shifted=bridge::moved.exchange(false);
 if(start||shifted||changed(eye,prevEye)){
  invoke<void>(attach,handle,v,eye,FALSE);
  prevEye=eye;
 }
 invoke<void>(setRotation,handle,rotation(prevEye,target),2,FALSE);
 // The first frame really is a cut.
 if(!start)keepCuts(before);
}
// Measures how fast the game's own camera turns, only for the log. It reads the view angle and
// changes nothing. Full stick to one side, or the mouse with the stick at rest.
struct GameLook {
 double at=0,since=0;float last=0,turned=0,best=0,swept=0;long counts=0,before=0;bool known=false;
 // heading in degrees, at in ms. Returns 1 for a stick result, 2 for a mouse result.
 int step(double now,float heading,int stickX,int stickY,long mouseTotal){
  const float d=known?fabsf(remainderf(heading-last,360)):0;const double passed=now-at;const long moved=mouseTotal-before;
  const bool good=known&&passed>0&&passed<100;
  last=heading;at=now;before=mouseTotal;known=true;
  int result=0;
  if(good&&abs(stickX)>32000&&!moved){
   since+=passed;
   // The first part is the game's own run-up.
   if(since>500)turned+=d;
   if(since>1300){best=turned/float((since-500)*.001);since=turned=0;result=1;}
  }else since=turned=0;
  if(good&&abs(stickX)<5000&&abs(stickY)<5000){
   if(moved||counts){swept+=d;counts+=moved;}
   if(counts>=1500)result=2;
  }else{swept=0;counts=0;}
  return result;
 }
};
inline void watchGame(const VhPad& pad){
 static GameLook look;static int lines=0;
 constexpr Id relative=0xFB7667553B540AC9ULL;
 if(handle>=0||fpv::on()||lines>=40||!nativeExists(relative)){look={};return;}
 const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
 const int what=look.step(ms,invoke<float>(relative),pad.thumbRX,pad.thumbRY,mouse::total.load());
 if(!what)return;
 char line[160];
 if(what==1)sprintf_s(line,"[RealDriversMod] Game camera stick=%.0f deg/s ours=%.0f",look.best,bridge::Look::stickYaw*57.29578f);
 else sprintf_s(line,"[RealDriversMod] Game camera mouse=%.6f rad/count ours=%.6f",look.swept/57.29578f/look.counts,bridge::Look::mouseTurn);
 logLine(line);++lines;look.swept=0;look.counts=0;
}
inline void update(Entity v,Vector3 vel,uint64_t now,const VhPad& pad,Vector3 nose){
 if(cameraMode==modeOff||failed){stop();return;}
 if(handle>=0&&owner!=v)stop();
 // First person from Vodka or Kerosene always wins.
 if(fpv::on()){stop();waitUntil=now+250;return;}
 // The right stick and the mouse turn this camera. Aiming and looking back
 // with the stick button still belong to the game camera.
 if((pad.buttons&XINPUT_GAMEPAD_RIGHT_THUMB)||(keys::state(VK_RBUTTON)&0x8000)){
  stop();waitUntil=now+800;return;
 }
 double sampleMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
 if(now<waitUntil||!travel.update(sampleMs,vel,nose)){stop();return;}
 if(handle<0)bridge::lookReset();
 if(mouse::start(now))logLine("[RealDriversMod] Mouse look ready");
 static bool mouseSeen=false;
 if(!mouseSeen&&mouse::seen){mouseSeen=true;logLine("[RealDriversMod] Mouse look receives movement");}
 bridge::lookInput(bridge::Look::stick(pad.thumbRX),bridge::Look::stick(pad.thumbRY),travel.moving,lookSpeed*.01f);
 bridge::lookNow(!bridge::driving,travel.dt,travel.yaw,travel.tilt);
 if(handle<0){
  for(Id id:{create,destroy,activate,render,visible,existsCam,position,setRotation,fov,coords,aim,cinema,probe,resultId})
   if(!nativeExists(id)){fail();return;}
 }
 if(invoke<BOOL>(aim)||invoke<BOOL>(cinema)){stop();waitUntil=now+500;return;}
 auto p=invoke<Vector3>(coords,v,FALSE);
 if(!std::isfinite(p.x+p.y+p.z)){stop();return;}
 // One vehicle-relative frame for eye and aim. The engine supplies translation.
 auto size=rig();
 auto eye=travel.offset({},-size.distance,size.height);
 auto target=travel.offset({},2.f,size.aim);
 auto pivot=travel.offset({},0,1.f);
 eye=travel.shorten(pivot,eye,clearView(v,world(p,pivot),world(p,eye)));
 bool start=handle<0;
 if(start){
  handle=invoke<int>(create,hash("default_scripted_camera"),FALSE);
  if(handle<0||!invoke<BOOL>(existsCam,handle)){handle=-1;fail();return;}
  owner=v;created=now;
  invoke<void>(activate,handle,TRUE);
  canSample=nativeExists(frameCount)&&nativeExists(frameTime);
  canObserve=canSample&&nativeExists(renderedPosition);
  smooth=nativeExists(attach)&&cutLayout(uintptr_t(getGameBase()));
 }else if(!invoke<BOOL>(existsCam,handle)||!ownsView()){fail();return;}
 if(runningFov!=cameraFov){runningFov=cameraFov;invoke<void>(fov,handle,float(cameraFov));}
 cutFlags=smooth?findCutFlags(uintptr_t(getGameBase()),handle):nullptr;
 // Scripts miss whole frames now and then. A world position then stays behind
 // for one frame, so the engine carries the camera with the car.
 if(start&&!cutFlags)smooth=false;
 // While the engine hook steers, send targets only and follow its direction.
 bool steered=!start&&cutFlags&&smooth&&
  bridge::steer(uintptr_t(cutFlags)-camFlags,travel.aim,travel.slope,travel.arm,travel.heading,travel.pitch,size);
 if(canSample){
  U tick=invoke<U>(frameCount);
  if(canObserve&&(!samples.frames||tick!=samples.frame))
   samples.observe(invoke<Vector3>(renderedPosition),hypotf(vel.x,vel.y)>5.f);
  p=samples.sample(p,vel,invoke<float>(frameTime),tick,!smooth&&travel.arm>.999f&&travel.lastLimit>.999f);
 }
 if(!smooth){
  invoke<void>(position,handle,world(p,eye),FALSE);
  invoke<void>(setRotation,handle,rotation(eye,target),2,FALSE);
 }else if(!steered)boundPose(v,eye,target,start);
 if(!steered){
  if(cutFlags)
   bridge::publish({uintptr_t(cutFlags)-camFlags,travel.heading,travel.pitch,travel.aim,travel.slope,travel.arm,travel.yaw,travel.tilt,size});
  else bridge::clear();
 }
 if(start){
  const auto before=threads();
  invoke<void>(render,TRUE,FALSE,0,TRUE,FALSE,0);
  asked.taken(before,threads());
  if(!cutFlags)logLine("[RealDriversMod] Camera cut filter unavailable");
  if(!bridge::ready)logLine("[RealDriversMod] Camera frame hook not ready");
  logLine(smooth?"[RealDriversMod] Drift chase cam bound to car":canSample?"[RealDriversMod] Drift chase cam sampled":"[RealDriversMod] Drift chase cam raw");
 }
}
}
