#pragma once
#include "keys.h"
#include "effects.h"
#include "driver_look.h"
// Independent of drift physics and of the transmission mode.
namespace tireFx {
inline Entity known{};
inline U id=0;
inline void identify(Entity v){
 if(v==known&&id)return;
 known=v;id=0;
 effects::owner=0;effects::frontWheel[0]=effects::frontWheel[1]=0;
 if(!v.valid())return;
 __try{
  alignas(16) Id guid[]={v.a,v.b};
  auto p=reinterpret_cast<manual::Ptr(*)(const void*)>(manual::base+0xd35050)(guid);
  if(!manual::pointer(p))return;
  U ecs=manual::at<U>(p,0x9c);
  if(!ecs)return;
  // Wheel list of the vehicle, front wheels first.
  if(!memcmp((void*)(manual::base+0x515d910),"\x89\xc8\x25\x00\x00\x3e\x00\x3d",8)){
   auto set=manual::component(0x515d910,ecs);
   if(set&&manual::at<int>(set,0x94)==4){
    auto list=manual::at<manual::Ptr>(set,0x98);
    if(manual::pointer(list))for(int i=0;i<2;i++)effects::frontWheel[i]=manual::at<manual::Ptr>(list,8*i);
   }
  }
  id=ecs;effects::owner=ecs;
 }__except(EXCEPTION_EXECUTE_HANDLER){id=0;effects::owner=0;}
}
// Sends the direction of travel to the first person camera, in the car's own frame.
inline void driverView(Entity v,ULONGLONG now){
 constexpr Id velocity=0x95BE623A0D24F67EULL,forward=0xA44F6468DBED263FULL,offset=0x4F1ED7B7E7660CD7ULL,
  behind=0x02FB2A5D701F2DB0ULL;
 if(!v.valid()||!fpv::on())return;
 for(Id need:{velocity,forward,offset,chase::coords})if(!nativeExists(need))return;
 // Keep the crosshair and the view to the rear untouched.
 if((nativeExists(chase::aim)&&invoke<BOOL>(chase::aim))||(nativeExists(behind)&&invoke<BOOL>(behind)))return;
 driverLook::fov=fpvFov>fpvFovStock?float(fpvFov):0.f;
 // Front wheels are known for cars with four wheels only.
 if(!fpvLimit||!effects::frontWheel[0].load()){driverLook::target=0;driverLook::stamp=now;return;}
 auto speed=invoke<Vector3>(velocity,v,FALSE),nose=invoke<Vector3>(forward,v),at=invoke<Vector3>(chase::coords,v,FALSE);
 auto top=invoke<Vector3>(offset,v,Vector3{0,0,1});
 const float up[3]={top.x-at.x,top.y-at.y,top.z-at.z};
 const float length=std::hypot(up[0],up[1],up[2]);
 if(!std::isfinite(speed.x+speed.y+speed.z+nose.x+nose.y+nose.z)||!(length>.8f&&length<1.2f))return;
 // Right is forward x up.
 const float side=speed.x*(nose.y*up[2]-nose.z*up[1])+speed.y*(nose.z*up[0]-nose.x*up[2])+speed.z*(nose.x*up[1]-nose.y*up[0]);
 // Same steering wish as the drift physics: stick, or A and D.
 VhPad pad{};float stick=getPadState(&pad)?-float(pad.thumbLX)/32768.f:0.f;
 const bool left=(keys::state('A')&0x8000)!=0,right=(keys::state('D')&0x8000)!=0;
 if(left||right)stick=float(int(left)-int(right));
 if(wheelIn::drive.active)stick=wheelIn::drive.steer;
 driverLook::upX=up[0];driverLook::upY=up[1];driverLook::upZ=up[2];
 driverLook::follow=std::clamp(cameraFollow*.01f,.3f,3.f);
 driverLook::target=driverLook::aim(speed.x*nose.x+speed.y*nose.y+speed.z*nose.z,side,driverLook::wish(stick),{fpvShare*.01f,float(fpvSteer),float(fpvLimit)});
 driverLook::stamp=now;
}
inline void stop(){
 driverLook::target=0;driverLook::stamp=0;
 effects::owner=0;known={};id=0;effects::stop();
}
inline void update(bool focus,bool blocked){
 static bool supported=false,tested=false;
 static unsigned lastReady=0;
 static ULONGLONG report=0;
 auto now=GetTickCount64();
 if(!tested&&getGameVersion()==1794606036U){tested=true;supported=manual::supported();}
 if(!supported)return;
 const bool on=addon::on.load();
 effects::volume=effects::loudness(on?squealVolume:100);
 auto trace=effects::marksFor(on?markStrength:100);
 effects::markInk=trace.ink;effects::markLayers=trace.layers;effects::markWidth=on?markSize*.01f:1.f;
 effects::wheelRange=on?float(steeringWheel):0.f;effects::cockpit=fpv::on();effects::wheelSoft=wheelSmooth*.01f;
 effects::wheelExtra=physicsActive?1.f+extraLock*.01f:1.f;
 effects::start(manual::base);
 motor::start(manual::base);
 if(unsigned r=effects::ready.load();r!=lastReady){
  char line[90];sprintf_s(line,"[RealDriversMod] Tire effects ready=%u fault=%u",r,effects::fault.load());logLine(line);lastReady=r;
 }
 // Hooks that never start would otherwise leave no trace in the log.
 static ULONGLONG waiting=0;static bool warned=false;
 if(effects::ready.load()){waiting=0;warned=false;}
 else if(!waiting)waiting=now;
 else if(!warned&&now-waiting>10000){warned=true;logLine("[RealDriversMod] Tire effects did not start");}
 Entity v=focus&&!blocked?vehicle():Entity{};
 if(v.valid()&&!(nativeExists(manual::driverSeat)&&invoke<Entity>(manual::driverSeat,v,-1)==invoke<Entity>(player)))v={};
 identify(v);
 driverView(v,now);
 if(now>=report){
  static unsigned posesBefore=0;
  if(unsigned n=effects::poses.load();n!=posesBefore){
   constexpr float deg=57.29578f;
   char line[300];sprintf_s(line,"[RealDriversMod] Steering wheel frames=%u firstPerson=%d signs=%u stockSide=%.0f range=%d smooth=%d wheelDeg=%.0f handDeg=%.0f peakDegPerSec=%.0f wishDeg=%.1f roadDeg=%.1f lockDeg=%.1f phase=%.3f fault=%u",n,int(fpv::on()),fpv::signs,effects::stockRange.load(),steeringWheel,wheelSmooth,effects::wheelAngle.load(),effects::handAngle.load(),effects::wheelPeak.exchange(0),effects::wishAngle.load()*deg,effects::roadAngle.load()*deg,effects::stockLock.load()*deg,effects::shownPhase.load(),effects::fault.load());logLine(line);
   auto& calm=effects::steady;
   sprintf_s(line,"[RealDriversMod] Steady wheelStepDeg=%.1f roadStepDeg=%.1f roadTurns=%u threads=%u secondWriter=%u",calm.wheel.load(),calm.road.load(),calm.turns.load(),calm.threads.load(),effects::inputWrites.exchange(0));logLine(line);
   calm.reset();
   posesBefore=n;
  }
  static unsigned looksBefore=0;
  if(unsigned n=driverLook::frames.load();n!=looksBefore&&v.valid()){
   constexpr Id relative=0xFB7667553B540AC9ULL;
   char line[260];sprintf_s(line,"[RealDriversMod] Driver look frames=%u targetDeg=%.0f viewDeg=%.0f gameDeg=%.0f share=%d steer=%d limit=%d fov=%.0f->%d fresh=%d fault=%u",n,driverLook::target.load()*57.29578f,driverLook::shown.load()*57.29578f,nativeExists(relative)?invoke<float>(relative)*57.29578f:0.f,fpvShare,fpvSteer,fpvLimit,driverLook::gameFov.load(),fpvFov>fpvFovStock?fpvFov:0,int(now-driverLook::stamp.load()<250),effects::fault.load());logLine(line);
   looksBefore=n;
  }
  static unsigned marksBefore=0;
  if(unsigned n=effects::marks.load();n!=marksBefore){
   char line[160];sprintf_s(line,"[RealDriversMod] Tire marks=%u opacity=%d->%d layers=%d width=%d%% fault=%u",n,effects::inkBefore.load(),effects::inkAfter.load(),effects::markLayers.load(),markSize,effects::fault.load());logLine(line);
   marksBefore=n;
  }
  report=now+3000;
 }
}
}
