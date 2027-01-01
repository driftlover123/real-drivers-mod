// Layout and gearbox synchronization adapted from Kerosene src/drivetrain_car.cpp
// (Daniel210191 and Kerosene contributors, MIT, see Kerosene-LICENSE.txt).
#pragma once
#include "keys.h"
#include <chrono>
#include <cmath>
#include "controls.h"
#include <Xinput.h>
#include "walk_back.h"
struct ShiftPad {
 WORD previous=0;
 bool connected=false;
 int sample(bool present,WORD buttons,bool enabled){
  WORD mask=binds::button(binds::PadDown)|binds::button(binds::PadUp);
  WORD now=buttons&mask;
  bool edge=enabled&&present&&connected&&!previous;
  connected=present;
  previous=present?now:0;
  if(!edge)return 0;
  return now==binds::button(binds::PadUp)?1:now==binds::button(binds::PadDown)?-1:0;
 }
};
namespace motor {void stop();void quit();bool gone();int start(uintptr_t);int publish(uintptr_t,uint64_t);unsigned samples();}
namespace manual {
using Ptr=uintptr_t;
constexpr Id driverSeat=0x8F49AC9944BF22DDULL,speedId=0x5ACC207E04945AEFULL;
struct Box {
 Entity vehicle{};
 Ptr t=0,engine=0,ratios=0,control=0;
 U ecs=0;
 int first=0,reverse=-1,count=0,lo=0,hi=0;
 int top()const{return count-first;}
 int physical(int gear)const{return gear<0?reverse:first+gear-1;}
};
Box held{};
int gear=0;
Ptr base=0;
bool touched=false,neutral=false,pedal=false;
const char* note="";
ULONGLONG until=0;
void tell(const char* msg){logLine(msg);note=msg;until=GetTickCount64()+2200;}
template<class T>T& at(Ptr p,int offset){return *reinterpret_cast<T*>(p+offset);}
bool pointer(Ptr p){return p>=65536&&p<0x800000000000ULL&&!(p&7);}
Ptr component(int rva,U ecs){return reinterpret_cast<Ptr(*)(U)>(base+rva)(ecs);}
bool supported(){
 if(getGameVersion()!=1794606036U||!nativeExists(driverSeat)||!nativeExists(speedId))return false;
 base=Ptr(getGameBase());
 if(!pointer(base))return false;
 const unsigned char accessor[]={0x89,0xc8,0x25,0,0,0x3e,0,0x3d,0,0,4,0,0x75,0x3a,0x81,0xe1};
 const unsigned char resolve[]={0x56,0x48,0x83,0xec,0x20,0xe8,0x76,0x22,0x70,0xff};
 const unsigned char channel[]={0x48,0x83,0xec,0x38,0x8b,0x44,0x24,0x60,0x4d,0x8b,0x10,0x4c,0x8d,0x44,0x24,0x30};
 const unsigned char stock[]={0xe8,0x6b,0x0d,0,0};
 __try{
  return !memcmp((void*)(base+0xd35050),resolve,sizeof resolve)&&
   !memcmp((void*)(base+0x5198b80),stock,sizeof stock)&&
   !memcmp((void*)(base+0x575280),accessor,13)&&
   !memcmp((void*)(base+0x5056860),accessor,sizeof accessor)&&
   !memcmp((void*)(base+0x4ec2d10),accessor,sizeof accessor)&&
   !memcmp((void*)(base+0x5299a50),channel,sizeof channel)&&
   !memcmp((void*)(base+0x50572a0),accessor,sizeof accessor);
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// The game clamps every requested gear to lo..hi. A range of one gear, or one that
// leaves reverse out, is a leftover lock of a manual mode and never the stock state.
bool unlockRange(Box& b){
 bool stuck=b.lo==b.hi||b.lo<0||b.hi>=b.count||b.lo>b.hi||(b.reverse>=0&&b.lo>b.reverse);
 if(stuck){b.lo=b.reverse>=0?b.reverse:b.first;b.hi=b.count-1;}
 return stuck;
}
bool inspect(Entity v,Box& b,bool* stuck=nullptr){
 __try{
  alignas(16) Id guid[]={v.a,v.b};
  Ptr p=reinterpret_cast<Ptr(*)(const void*)>(base+0xd35050)(guid);
  if(!pointer(p))return false;
  b.vehicle=v;b.ecs=at<U>(p,0x9c);
  if(!b.ecs||component(0x575280,b.ecs))return false;
  Ptr trans=component(0x5056860,b.ecs),motor=component(0x50572a0,b.ecs);
  if(!pointer(trans)||!pointer(motor))return false;
  b.control=component(0x4ec2d10,b.ecs);
  if(!pointer(b.control))return false;
  b.engine=at<Ptr>(motor,0xf0);
  Ptr t=b.t=trans+0x10;
  b.ratios=at<Ptr>(t,0x28);
  if(!pointer(b.engine)||!pointer(b.ratios)||at<unsigned char>(t,0xf5))return false;
  b.count=at<int>(t,0xd4);b.first=at<int>(t,0xe8);b.reverse=at<int>(t,0xe4);
  b.lo=at<int>(t,0xdc);b.hi=at<int>(t,0xd8);
  if(b.count<2||b.count>16||b.first<0||b.first>=b.count||b.top()<2||
    b.reverse< -1||b.reverse>=b.first)return false;
  bool locked=unlockRange(b);
  if(stuck)*stuck=locked;
  int i=at<int>(t,0xc4);
  return i>=0&&i<b.count&&(i>=b.first||i==b.reverse);
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void clutch(Ptr t,bool engage){
 at<float>(t,0x58)=at<float>(t,0x60)=engage?1.f:0.f;
 at<unsigned char>(t,0x6c)=engage?0:1;
}
bool matches(const Box& b){
 return b.t&&component(0x5056860,b.ecs)+0x10==b.t&&
  at<int>(b.t,0xd4)==b.count&&at<int>(b.t,0xe8)==b.first&&
  at<int>(b.t,0xe4)==b.reverse&&at<Ptr>(b.t,0x28)==b.ratios;
}
void restore(const Box& b){
 at<int>(b.t,0xdc)=b.lo;at<int>(b.t,0xd8)=b.hi;
 if(neutral||pedal)clutch(b.t,true);
}
// Tachometer values while the game shifts. Only reads.
bool gauge(const Box& b,float& rpm,float& limit,int& shown){
 __try{
  const int now=at<int>(b.t,0xc4);
  if(now<0||now>=b.count)return false;
  shown=now==b.reverse?-1:now-b.first+1;
  rpm=at<float>(b.engine,0x34)*9.5492966f;limit=at<float>(b.engine,0x70)*9.5492966f;
  return rpm>=0&&rpm<40000&&limit>=1000&&limit<=25000;
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
struct FreeRev {
 float value=0;
 ULONGLONG last=0;
 void reset(){value=0;last=0;}
 // heavy: how much slower the engine changes its speed, 1 is the original.
 float step(ULONGLONG now,float rpm,float idle,float limit,float gas,float heavy=1){
  if(!(idle>=300&&idle<limit*.6f))idle=std::min(850.f,limit*.4f);
  if(!last)value=rpm;
  float ms=last?float(std::min<ULONGLONG>(now-last,100)):0.f;
  last=now;
  float target=idle+(limit-idle)*std::clamp(gas,0.f,1.f);
  value=std::clamp(value+std::clamp(target-value,-5.f*ms/heavy,10.f*ms/heavy),idle,limit);
  return value;
 }
} rev;
namespace motorApi {
inline Id pack(U id,float gas,float rpm,float idle,float limit){
 if(!id||!std::isfinite(gas)||!std::isfinite(rpm)||!(limit>idle))return 0;
 auto unit=[](float v){return Id(std::clamp(v,0.f,1.f)*65535.f+.5f);};
 return (Id(id)<<32)|(unit(gas)<<16)|unit((rpm-idle)/(limit-idle));
}
}
// One transfer on the closing edge. Never hold the engine above wheel speed. The game
// drops the energy of the faster engine, drift::driveline hands it to the wheels.
unsigned kicks=0;
float kickSpeed=0,kickTop=0;
void engage(const Box& b,bool released,float gas,float brake,float& rpm,float limit,ULONGLONG now){
 if(!released||neutral||!rev.last||now-rev.last>=250||gas<=.3f||brake>.1f)return;
 float launch=std::min(limit,rev.value);
 if(gear>0){
  ++kicks;kickSpeed=launch/9.5492966f;kickTop=limit/9.5492966f;
  char line[120];sprintf_s(line,"[RealDriversMod] Clutch in: gear=%d engine=%.0f gas=%.2f strength=%d",gear,launch,gas,clutchKick);logLine(line);
 }
 if(launch>rpm){rpm=launch;at<float>(b.engine,0x34)=rpm/9.5492966f;}
}
// Frees a gearbox that an earlier plugin instance left locked. Once per gearbox.
void repair(Entity v){
 static Ptr checked=0;
 Box b{};bool stuck=false;
 if(!supported()||!inspect(v,b,&stuck)||b.t==checked)return;
 checked=b.t;
 if(!stuck)return;
 __try{
  char line[140];
  sprintf_s(line,"[RealDriversMod] Gear lock %d-%d left behind, stock range %d-%d restored",at<int>(b.t,0xdc),at<int>(b.t,0xd8),b.lo,b.hi);
  at<int>(b.t,0xdc)=b.lo;at<int>(b.t,0xd8)=b.hi;clutch(b.t,true);
  logLine(line);
 }__except(EXCEPTION_EXECUTE_HANDLER){logLine("[RealDriversMod] Gear lock repair failed");}
}
// Final Drive and gear ratios of the driven car, with automatic and manual shifting and also without
// drift physics. Leaving the car, switching the mod off and unloading bring the original back.
finalGear::Drive finalNow;
gearSet::Set gearsNow;
U finalEcs=0;
int wheelCount(U ecs);
// Rolling radius of the driven wheels, 0 when unknown. The front wheels come first.
float drivenRadius(U ecs){
 const int n=wheelCount(ecs);
 if(n<2)return 0;
 const Ptr list=at<Ptr>(component(0x515d910,ecs),0x98);
 const Ptr wheel=pointer(list)?at<Ptr>(list,driveLayout==1?0:8*(n-1)):0;
 return pointer(wheel)?at<float>(wheel,0x1290):0;
}
bool finalLive(){return finalNow.box&&component(0x5056860,finalEcs)+0x10==finalNow.box;}
void releaseFinal(){
 finalStock=0;gearView={};gearShape={};
 if(!finalNow.box)return;
 __try{
  const bool live=finalLive();
  gearsNow.back(live&&at<Ptr>(finalNow.box,0x28)==gearsNow.list);
  finalNow.back(live);
 }__except(EXCEPTION_EXECUTE_HANDLER){finalNow={};gearsNow={};}
}
// Called inside the guard of driveFinal.
void showGears(Entity v,Ptr t,U ecs,int gears){
 gearSet::View show;
 const gearSet::Layout l{gears,at<int>(t,0xe8),at<int>(t,0xe4)};
 const Ptr list=at<Ptr>(t,0x28);
 static int lines=0;
 float before[gearSet::limit];memcpy(before,gearsNow.written,sizeof before);
 // One gear needs no page. Reverse alone does not count.
 if(!pointer(list)||l.forward()<2||!gearsNow.step(t,list,v.a,v.b,l,gearPercent)){gearView={};gearShape={};return;}
 gearShape=l;memcpy(gearStock,gearsNow.stock,sizeof gearStock);
 show.forward=std::min(l.forward(),gearSet::most);show.reverse=l.reverse>=0;
 for(int i=0;i<l.count;++i)if(int s=l.slot(i);s>=0){show.stock[s]=fabsf(gearsNow.stock[i]);show.now[s]=fabsf(gearsNow.written[i]);}
 show.finalStock=finalNow.stock;show.finalNow=finalNow.written;
 const int now=at<int>(t,0xc4);show.gear=now>=0&&now<l.count?std::max(0,l.slot(now)):0;
 const Ptr motor=component(0x50572a0,ecs),engine=pointer(motor)?at<Ptr>(motor,0xf0):0;
 if(pointer(engine)){show.engine=at<float>(engine,0x34);show.top=at<float>(engine,0x70);}
 show.radius=drivenRadius(ecs);
 show.speed=invoke<float>(speedId,v)*3.6f;
 gearView=show;
 if(memcmp(before,gearsNow.written,sizeof before)&&lines<200){
  ++lines;
  char line[300];int n=sprintf_s(line,"[RealDriversMod] Gears: radius=%.3f maxRpm=%.0f final=%.3f ratios",show.radius,show.top*9.5492966f,finalNow.written);
  for(int i=0;i<l.count;++i)n+=sprintf_s(line+n,sizeof line-n," %.2f/%.2f",gearsNow.stock[i],gearsNow.written[i]);
  logLine(line);
 }
}
void driveFinal(Entity v,bool driver,int percent){
 if(!driver||!v.valid()||!supported()){releaseFinal();return;}
 float before=finalNow.stock,was=finalNow.written;
 bool ok=false,fresh=false;
 __try{
  alignas(16) Id guid[]={v.a,v.b};
  Ptr p=reinterpret_cast<Ptr(*)(const void*)>(base+0xd35050)(guid);
  U ecs=pointer(p)?at<U>(p,0x9c):0;
  Ptr trans=ecs&&!component(0x575280,ecs)?component(0x5056860,ecs):0;
  Ptr t=pointer(trans)?trans+0x10:0;
  const int gears=t?at<int>(t,0xd4):0;
  // 0xf5 marks a gearbox without fixed gears.
  if(gears>=1&&gears<=16&&!at<unsigned char>(t,0xf5)){
   fresh=t!=finalNow.box;
   if(fresh&&(finalNow.carA!=v.a||finalNow.carB!=v.b)){
    const bool live=finalLive();
    gearsNow.back(live&&at<Ptr>(finalNow.box,0x28)==gearsNow.list);finalNow.back(live);
   }
   ok=finalNow.step(t,v.a,v.b,percent);finalEcs=ecs;
   if(ok)showGears(v,t,ecs,gears);
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
 if(!ok){releaseFinal();return;}
 finalStock=finalNow.stock;
 static int lines=0;
 if((fresh||before!=finalNow.stock||was!=finalNow.written)&&lines<200){
  ++lines;
  char line[140];sprintf_s(line,"[RealDriversMod] Final drive: original=%.3f now=%.3f (%d%%)%s",finalNow.stock,finalNow.written,percent,fresh?" new gearbox":"");logLine(line);
 }
}
struct ForwardShift {
 Ptr box=0;
 int target=0;
 ULONGLONG started=0;
 int queued=0;
} forwardShift;
walkBack::State walking;
bool handed=false; // the game has pedals and gearbox while a motorcycle is pushed back
void release(){
 handed=false;walking={};
 forwardShift={};
 rev.reset();motor::stop();
 bool done=!touched;
 __try{if(touched&&matches(held)){restore(held);done=true;}}
 __except(EXCEPTION_EXECUTE_HANDLER){}
 if(!done)logLine("[RealDriversMod] Gearbox not restored");
 held={};touched=neutral=pedal=false;gear=0;
}
int select(const Box& b,int current,int delta,float rpm,float limit,float factor){
 int next=std::clamp(current+delta,b.reverse<0?0:-1,b.top());
 if(next==current)return current;
 if(next>0&&current>next&&(!std::isfinite(factor)||factor<=0||rpm*factor>limit*.99f)){
  tell("RPM too high");return current;
 }
 return next;
}
bool apply(const Box& b,int delta,float speed,float& rpm,float& maxRpm,bool pressed=false,ULONGLONG clockMs=GetTickCount64()){
 Ptr t=b.t;
 int now=at<int>(t,0xc4);
 if(now<0||now>=b.count)return false;
 if(!touched)gear=now==b.reverse?-1:now-b.first+1;
 rpm=at<float>(b.engine,0x34)*9.5492966f;
 maxRpm=at<float>(b.engine,0x70)*9.5492966f;
 if(!(rpm>=0&&rpm<40000&&maxRpm>=1000&&maxRpm<=25000))return false;
 // Forward shifts without the clutch use the game's own shift progression.
 // Never keep resetting the timer or the effective drive ratio mid-shift.
 auto& change=forwardShift;
 bool forceSync=false;
 if(change.box){
  if(change.box!=t||pressed||pedal||!touched||neutral)change={};
  else if(now==change.target){
   char msg[100];sprintf_s(msg,"[RealDriversMod] Stock shift into %d took %llu ms",gear,clockMs-change.started);logLine(msg);
   if(!delta)delta=change.queued;
   change={};
  }else if(!stockShifts||clockMs-change.started>=1500){
   logLine("[RealDriversMod] Stock shift unfinished, syncing selected gear");
   change={};forceSync=true;delta=0;
  }else{
   if(delta)change.queued=delta;
   at<int>(t,0xdc)=at<int>(t,0xd8)=change.target;
   if(at<int>(t,0xcc)!=change.target)at<int>(t,0xcc)=change.target;
   return true;
  }
 }
 float factor=1;
 if(delta<0&&gear>1){
  // A gear lever can skip gears.
  int i=b.physical(gear),lower=b.physical(std::max(1,gear+delta));
  factor=at<float>(b.ratios,4*lower)/at<float>(b.ratios,4*i);
 }
 int next=select(b,gear,delta,rpm,maxRpm,factor);
 if(next!=gear&&(next<=0||gear<=0)){
  char line[120];
  sprintf_s(line,"[RealDriversMod] Shift %d -> %d at %.1f km/h",gear,next,speed*3.6f);
  logLine(line);
 }
 // LB selects a gear without engaging its ratio until the pedal comes up.
 if(pressed){
  touched=true;neutral=next==0;gear=next;clutch(t,false);
  return true;
 }
 if(!next){
  touched=neutral=true;gear=0;clutch(t,false);return true;
 }
 int i=b.physical(next);
 if(i<0||i>=b.count)return false;
 float effective=at<float>(b.ratios,4*i)*at<float>(t,0x78);
 if(!(fabsf(effective)>.0001f&&fabsf(effective)<1000))return false;
 touched=true;
 at<int>(t,0xdc)=at<int>(t,0xd8)=i;
 if(stockShifts&&!forceSync&&!pedal&&!neutral&&gear>0&&next>0&&next!=gear&&now==b.physical(gear)){
  change={t,i,clockMs,0};
  at<float>(t,0x70)=0.f;
  at<int>(t,0xcc)=i;
  gear=next;
  return true;
 }
 if(pedal||i!=now||neutral||next!=gear){
  at<int>(t,0xc4)=at<int>(t,0xcc)=i;
  at<float>(t,0x70)=0;at<float>(t,0x84)=effective;clutch(t,true);
 }else if(at<int>(t,0xcc)!=i){
  at<int>(t,0xcc)=i;at<float>(t,0x70)=0;
 }
 neutral=false;gear=next;return true;
}
void clutchPedal(const Box& b,bool pressed){
 if(pressed||pedal)clutch(b.t,!pressed&&!neutral);
 pedal=pressed;
}
// The physics thread continues between script ticks. A short-lived driver
// override keeps the wheels off throttle during that gap and expires on unload.
using WritePedal=int64_t(*)(Ptr,Id,const float*,int,int);
void applyPedals(const Box& b,float gas,float brake,float& rpm,float limit,ULONGLONG now,WritePedal write,bool split=false){
 // The driver channel uses signed throttle. Brake is always unsigned.
 // Own both channels even with LT released. Otherwise the game's automatic
 // direction logic can translate RT into braking while rolling backwards.
 const bool open=pedal||neutral;
 const float demand=std::clamp(gas,0.f,1.f);
 float throttle[2]={open?0.f:(gear<0?-demand:demand),0};
 float braking[2]={split?0.f:std::clamp(brake,0.f,1.f),0};
 write(b.control,0xEA0151DC00000000ULL,throttle,1,80);
 write(b.control,0x0E83633C00000000ULL,braking,1,80);
 if(!open){rev.reset();return;}
 // Without load a real engine also revs out at part throttle, that is what a clutch kick needs.
 const float revGas=pedal&&!neutral?std::min(1.f,gas*1.6f):gas;
 rpm=rev.step(now,rpm,at<float>(b.engine,0x74)*9.5492966f,limit,revGas,1+.005f*engineInertia);
}
void logTransition(const Box& b,float gas,float brake,float rpm,ULONGLONG now){
 static ULONGLONG end=0,next=0;
 static int previous=0;
 if(previous!=gear&&gear==1&&previous==0){end=now+3000;next=0;}
 previous=gear;
 if(gear!=1||now>=end||now<next)return;
 next=now+250;
 constexpr Id velocity=0x95BE623A0D24F67EULL,forward=0xA44F6468DBED263FULL;
 if(!nativeExists(velocity)||!nativeExists(forward))return;
 auto vel=invoke<Vector3>(velocity,b.vehicle,FALSE);
 auto fwd=invoke<Vector3>(forward,b.vehicle);
 float kmh=3.6f*(vel.x*fwd.x+vel.y*fwd.y+vel.z*fwd.z);
 char line[160];
 sprintf_s(line,"[RealDriversMod] G1 forward=%.2f km/h throttle=%.2f brake=%.2f rpm=%.0f",kmh,pedal?0.f:gas,brake,rpm);
 logLine(line);
}
// Undoes gear lock and clutch once and then only watches. apply() brings the gear back.
bool handOver(const Box& b,float& rpm,float& limit){
 __try{
  if(!matches(b))return false;
  if(!handed){
   if(!touched){const int now=at<int>(b.t,0xc4);gear=now==b.reverse?-1:now-b.first+1;}
   at<int>(b.t,0xdc)=b.lo;at<int>(b.t,0xd8)=b.hi;
   // From neutral the box may still hold any gear. First gear is what the game has at rest.
   at<int>(b.t,0xc4)=at<int>(b.t,0xcc)=b.first;at<float>(b.t,0x70)=0;
   at<float>(b.t,0x84)=at<float>(b.ratios,4*b.first)*at<float>(b.t,0x78);
   clutch(b.t,true);
   forwardShift={};rev.reset();touched=true;pedal=false;handed=true;
  }
  motor::publish(base,0);
  rpm=at<float>(b.engine,0x34)*9.5492966f;limit=at<float>(b.engine,0x70)*9.5492966f;
  return rpm>=0&&rpm<40000&&limit>=1000&&limit<=25000;
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool drive(const Box& b,int delta,float speed,float& rpm,float& limit,bool pressed,float gas,float brake,bool split){
 __try{
  if(!matches(b)||component(0x4ec2d10,b.ecs)!=b.control||!apply(b,delta,speed,rpm,limit,pressed))return false;
  float measured=rpm;
  bool released=pedal&&!pressed;
  clutchPedal(b,pressed);
  auto now=GetTickCount64();
  engage(b,released,gas,brake,rpm,limit,now);
  applyPedals(b,gas,brake,rpm,limit,now,reinterpret_cast<WritePedal>(base+0x5299a50),split);
  float idle=at<float>(b.engine,0x74)*9.5492966f;
  if(!(idle>=300&&idle<limit*.6f))idle=std::min(850.f,limit*.4f);
  Id voice=(pressed||neutral)?motorApi::pack(b.ecs,gas,rpm,idle,limit):0;
  int audio=motor::publish(base,voice);
  static int lastState=0;
  if(lastState!=audio){
   if(audio==2)logLine("[RealDriversMod] Engine audio connected");
   if(audio<0)logLine("[RealDriversMod] Engine audio unavailable");
   lastState=audio;
  }
  static ULONGLONG report=0;
  if(voice&&now>=report){
   char data[160];sprintf_s(data,"[RealDriversMod] free gear=%d LB=%d gas=%.2f physical=%.0f free=%.0f speed=%.1f audio=%u",gear,int(pressed),gas,measured,rpm,speed*3.6f,motor::samples());logLine(data);
   report=now+750;
  }
  logTransition(b,gas,brake,measured,now);
  static ULONGLONG next=0;
  if(!pressed&&gear<0&&(gas>0||brake>0)){
   if(now>=next){
    char line[150];
    sprintf_s(line,"[RealDriversMod] R throttle=%.2f brake=%.2f speed=%.2f km/h",-gas,brake,speed*3.6f);
    logLine(line);next=now+750;
   }
  }else if(!pressed)next=0;
  else if(now>=next){
   char line[160];
   sprintf_s(line,"[RealDriversMod] LB gear=%d gas=%.2f brake=%.2f speed=%.2f km/h measured=%.0f target=%.0f rpm",gear,gas,brake,speed*3.6f,measured,rpm);
   logLine(line);next=now+500;
  }
  return true;
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
constexpr Id onWheels=0xD69AB11FF2A2EE6AULL;
bool splitReady(const Box& b){
 return (drift::ready.load()&1)&&!(drift::fault.load()&1)&&drift::canSplit(b.t,GetTickCount64());
}
// Drift physics with the game's automatic: one or two gears above its own choice.
void raiseGear(Ptr t){
 static int stock=0,actual=0;
 static bool warned=false;
 static ULONGLONG waiting=0;
 auto now=GetTickCount64();
 gearUp::request(t,now,autoGearPlus);
 if(gearUp::ready){
  waiting=0;
  int s=gearUp::stockGear,a=gearUp::actualGear;
  if(s!=stock||a!=actual){
   char line[90];sprintf_s(line,"[RealDriversMod] Automatic offset: game gear %d, driving %d",s,a);logLine(line);
   stock=s;actual=a;
  }
 }else if(!waiting)waiting=now+6000;
 else if(now>waiting&&!warned){warned=true;logLine("[RealDriversMod] Automatic offset unavailable");}
}
// Number of wheels, -1 when it cannot be read.
int wheelCount(U ecs){
 __try{
  if(memcmp((void*)(base+0x515d910),"\x89\xc8\x25\x00\x00\x3e\x00\x3d",8))return -1;
  auto set=component(0x515d910,ecs);
  const int n=pointer(set)?at<int>(set,0x94):-1;
  return n>0&&n<=32?n:-1;
 }__except(EXCEPTION_EXECUTE_HANDLER){return -1;}
}
int wheelsOf(const Box& b){
 static Ptr seen=0;static int wheels=-1;
 if(b.t!=seen){
  seen=b.t;wheels=wheelCount(b.ecs);
  char line[100];sprintf_s(line,"[RealDriversMod] Chase cam vehicle: wheels=%d reverse=%d",wheels,int(b.reverse>=0));logLine(line);
 }
 layoutFits=wheels<0||wheels==4;
 return wheels;
}
bool chaseSuits(const Box& b){
 chaseSkipped=!chaseFits(wheelsOf(b),b.reverse>=0);
 return !chaseSkipped;
}
// Buttons and keys belong to the phone, so nobody can shift by hand. The automatic drives until
// the phone is closed, then the manual gearbox returns. Physics and camera on Auto stay on.
struct Lend {
 bool on=false;
 // -1: to the automatic, 1: back to manual.
 int step(bool phone,bool canShift,bool isManual,bool sameCar){
  if(on&&(!sameCar||isManual)){on=false;if(!sameCar)return 0;}
  if(phone&&!canShift){
   if(!isManual)return 0;
   on=true;return -1;
  }
  if(!on)return 0;
  on=false;return 1;
 }
};
inline Lend lend;
inline Entity lendCar{};
inline bool manualMode(){return held.t||lend.on;}
void dynamics(Entity v,bool driver,bool playing,bool hand,const VhPad& pad,bool connected,
              float throttle=0,float braking=0,bool split=false){
 static bool lastOverlap=false;
 static drift::Motion motion;
 static drift::DriverAngle driverAngle;
 static drift::Recovery recovery;
 static drift::Straight straight;
 static uint64_t straightAt=0;
 static bool wasSteering=false,wasHand=false;
 static ULONGLONG handSample=0;
 static unsigned lastReady=0,lastFault=0,lastB=0,lastT=0;
 static ULONGLONG next=0;
 Box b{};
 static unsigned lastMarks=0;
 if(const unsigned marks=drift::drivenOurs.load();marks!=lastMarks){
  lastMarks=marks;
  logLine(!marks?"[RealDriversMod] Driven wheels: as from the factory":marks==3?"[RealDriversMod] Driven wheels: front added":marks==12?"[RealDriversMod] Driven wheels: rear added":"[RealDriversMod] Driven wheels: some added");
 }
 if(driver&&playing&&driftEnabled(manualMode())&&(held.t||supported())&&(held.t||inspect(v,b))){
  if(held.t)b=held;
  if(!held.t)motor::publish(base,0);
  // Pushing a motorcycle back needs the game's own first gear.
  if(!held.t)walking.step(b.reverse<0,false,throttle,braking,invoke<float>(speedId,v));
  if(raiseAutomatic(held.t!=0)&&!walking.on)raiseGear(b.t);else gearUp::clear();
  if(!physicsActive)logLine("[RealDriversMod] Drift physics active");
  physicsActive=true;
  auto now=GetTickCount64();
  // GetTickCount64 moves in steps of about 15 ms, most of a frame. Rates need better.
  auto precise=uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
  drift::Request request{b.t,b.engine,now,hand?handLock:0,invoke<float>(speedId,v)};
  Vector3 travelVelocity{},nose{};
  wheelsOf(b);
  if(layoutFits&&(drift::ready.load()&17)==17&&!(drift::fault.load()&17))request.layout=driveLayout;
  auto scales=drift::steeringScales(request,awdCaster,awdYaw);
  const int driverCap=driftCap+(scales.awd?awdSteer:0);
  float beta=0;bool forwardTravel=false;
  yawAvailable=(drift::ready.load()&32)&&!(drift::fault.load()&32);
  constexpr Id forward=0xA44F6468DBED263FULL;
  if(nativeExists(forward)){
   auto fwd=invoke<Vector3>(forward,v);nose=fwd;
   float norm=std::hypot(fwd.x,fwd.y);
   float stick=connected?-float(pad.thumbLX)/32768.f:0.f;
   stick=std::copysign(std::clamp((fabsf(stick)-.12f)/.88f,0.f,1.f),stick);
   bool left=(keys::state('A')&0x8000)!=0,right=(keys::state('D')&0x8000)!=0;
   if(left||right)stick=float(int(left)-int(right));
   float stock=drift::lockOwner.load()==b.t?drift::stockAngle.load():38.f;
   constexpr Id velocity=0x95BE623A0D24F67EULL;
   if(nativeExists(velocity)&&norm>.5f&&norm<1.1f){
    auto vel=invoke<Vector3>(velocity,v,FALSE);
    travelVelocity=vel;
    forwardTravel=vel.x*fwd.x+vel.y*fwd.y>0;
    beta=drift::slideAngle(vel.x,vel.y,fwd.x/norm,fwd.y/norm,request.speed);
   }
   // A steering wheel has its own angle, without the limits for a stick.
   if(wheelIn::drive.active){driverAngle={};stick=std::clamp(wheelIn::drive.steer*wheelRatio*.01f,-1.f,1.f);}
   else stick=driverAngle.update(b.t,precise,stick,stock,extraLock,fabsf(request.speed)*3.6f,
                            stickRate,limitSpeed,driverCap,left||right);
   if(norm>.5f&&norm<1.1f){
    motion.update(b.t,precise,fwd.x/norm,fwd.y/norm,stick,assist*scales.yaw,extraLock,beta,smoothMs,
                  {trailGain,stock,forwardTravel,driftStart,driftFull,scales.caster});
    // Works in every physics step, see YawDamper. The brake belongs to the direct coupling
    // of the wheel. A car in the air turns freely,
    // a wheel that lifts for a moment changes nothing.
    static ULONGLONG grounded=0;
    if(!nativeExists(onWheels)||invoke<BOOL>(onWheels,v))grounded=now;
    if(norm>.5f&&now-grounded<400){
     const bool wheel=wheelIn::drive.active;
     request.yawInertia=float(wheel?wheelInertia:yawInertia);
     if(wheel&&ffbModel!=savedModel){request.yawBrake=float(yawBrake);request.yawLimit=float(yawLimit);
      // Without drift assist the 1:1 wheel has nothing that keeps the car on its line.
      const float passed=std::clamp(float(precise-straightAt)*.001f,.001f,.1f);
      const float share=straight.step(b.t,passed,forwardTravel?request.speed:0.f,beta,effects::roadAngle.load()*57.29578f,drift::rearSpin.load()/3.6f-request.speed,hand||pedal);
      request.straight=share*straightHold;request.yawWanted=straight.wanted;
      request.rearHold=share*rearGrip*.01f*drift::curve(14,30,request.speed);
     }else straight={};
    }else straight={};
    straightAt=precise;drift::straightShare=straight.value;
    request.blend=motion.blend;request.demand=motion.demand;
   }else {motion={};driverAngle={};}
  }else {motion={};driverAngle={};}
  if(chaseEnabled(manualMode())&&chaseSuits(b))chase::update(v,travelVelocity,now,pad,nose);else chase::stop();
  if(!held.t&&split){
   split=splitReady(b);
   if(split){
    float released[2]={};
    reinterpret_cast<WritePedal>(base+0x5299a50)(b.control,0x0E83633C00000000ULL,released,1,45);
   }
  }
  request.visual=wheelVisual;
  request.frontOnly=split;
  request.pressure=split?braking:0;
  request.loss=slipLoss;request.grip=baseGrip;request.lockLoss=lockLoss;
  request.recovery=recovery.update(b.t,now,hand||pedal,throttle,braking,recoverPower,boostMs);
  if(neutral||gear<0)request.recovery=0;
  request.inertia=engineInertia;request.kickPower=clutchKick;request.kick=kicks;request.kickSpeed=kickSpeed;request.kickTop=kickTop;
  static ULONGLONG lineAt=0;
  if(now>=lineAt&&drift::lineSteps.load()+drift::lineRejects.load()){
   lineAt=now+3000;
   char line[260];sprintf_s(line,"[RealDriversMod] Driveline extra=%d%% engine=%.2f wheels=%.2f added=%.2f steps=%u rejects=%u kicks=%u kickSteps=%u kickNm=%.0f rpm=%.0f rearKmh=%d",engineInertia,drift::lineEngine.load(),drift::lineWheels.load(),drift::lineAdded.load(),drift::lineSteps.load(),drift::lineRejects.load(),kicks,drift::kickSteps.load(),drift::kickTorque.load(),at<float>(b.engine,0x34)*9.5492966f,drift::rearSpin.load());logLine(line);
  }
  drift::submit(request);
  unsigned ready=drift::ready.load(),bad=drift::fault.load(),nb=drift::brakes.load(),nt=drift::turns.load();
  if(wasHand!=hand)handSample=hand?now+120:0;
  if(lastOverlap!=request.frontOnly||(handSample&&now>=handSample)||wasHand!=hand||wasSteering!=(request.blend>0)||lastReady!=ready||lastFault!=bad||(now>=next&&(nb!=lastB||nt!=lastT||yawInertia||request.frontOnly||request.layout))){
   char line[1100];sprintf_s(line,"[RealDriversMod] Drift ready=%u fault=%u rear=%u steer=%u assist=%u tire=%u slip=%u power=%u yawDeg=%.1f stock=%.1f kmh=%.1f stickDeg=%.1f beta=%.1f trailDeg=%.1f blend=%.3f rawYawDeg=%.1f spinZ=%.3f yawSteps=%u yawRejects=%u excessDeg=%.1f mass=%.0f yawInertia=%.0f yawEffect=%.2f lockFrames=%u hand=%d slipRL=%u longRL=%u latRL=%u frontOnly=%d frontFrames=%u clipped=%u gas=%.2f brake=%.2f visualFrames=%u scale=%.3f wheelDeg=%.2f visualDeg=%.2f layout=%d driveFrames=%u shaftFrames=%u groups=%d routed=%u rejected=%u loaded=%u frontPct=%d->%d setup=%u skipped=%u stockFront=%d diffMask=%d wheelKmh=%d/%d weights=%u weightRejected=%u casterScale=%.2f yawScale=%.2f capDeg=%d",ready,bad,nb,nt,drift::assisted.load(),drift::contacts.load(),drift::gripFrames.load(),drift::recovered.load(),motion.yaw*57.29578f,drift::lockOwner==b.t?drift::stockAngle.load():0.f,request.speed*3.6f,driverAngle.degrees,beta,motion.trailDeg,request.blend,motion.rawYaw*57.29578f,drift::yawRate.load(),drift::yawSteps.load(),drift::yawRejects.load(),drift::yawExcess.load()*57.29578f,drift::yawMass.load(),drift::yawInertiaZ.load(),drift::yawEffect.load(),drift::limitFrames.load(),int(hand),drift::rearSlip.load(),drift::rearLong.load(),drift::rearLat.load(),int(request.frontOnly),drift::frontFrames.load(),drift::frontClips.load(),throttle,braking,drift::visualFrames.load(),drift::modelScale.load(),drift::wheelDeg.load(),drift::visualDeg.load(),request.layout,drift::driveFrames.load(),drift::shaftFrames.load(),drift::groupsSeen.load(),drift::groupFrames.load(),drift::groupRejects.load(),drift::loadedFrames.load(),request.layout?drift::frontBefore.load():-1,request.layout?drift::frontAfter.load():-1,drift::setupFrames.load(),drift::setupRejects.load(),request.layout?drift::nativeFront.load():-1,drift::diffMask.load(),drift::frontSpin.load(),drift::rearSpin.load(),drift::weightFrames.load(),drift::weightRejects.load(),scales.caster,scales.yaw,driverCap);logLine(line);
   if(now>=handSample)handSample=0;
   lastOverlap=request.frontOnly;wasHand=hand;wasSteering=request.blend>0;lastReady=ready;lastFault=bad;lastB=nb;lastT=nt;next=now+3000;
  }
 }else{
  gearUp::clear();
  drift::submit({});motion={};driverAngle={};recovery={};drift::lockOwner=0;
  if(physicsActive){
   logLine("[RealDriversMod] Drift physics inactive");
   if(!held.t)motor::stop();
  }
  physicsActive=false;drift::brakeOwner=0;lastOverlap=false;
  wasSteering=wasHand=false;handSample=next=0;
  // The camera also works on the car's own physics. Boats and aircraft have no gearbox.
  constexpr Id forward=0xA44F6468DBED263FULL,velocity=0x95BE623A0D24F67EULL;
  if(driver&&playing&&chaseEnabled(manualMode())&&nativeExists(forward)&&nativeExists(velocity)&&(held.t||(supported()&&inspect(v,b)))&&chaseSuits(held.t?held:b)){
   if(!held.t)motor::publish(base,0);
   chase::update(v,invoke<Vector3>(velocity,v,FALSE),GetTickCount64(),pad,invoke<Vector3>(forward,v));
  }else chase::stop();
 }
}
struct Resume {
 Box car{};
 int selected=0;
 bool same(const Box& b)const{
  return car.t&&b.vehicle==car.vehicle&&b.ecs==car.ecs&&b.t==car.t&&b.engine==car.engine&&
         b.control==car.control&&b.ratios==car.ratios&&b.count==car.count&&
         b.first==car.first&&b.reverse==car.reverse;
 }
 bool restoreSelection(const Box& b)const{
  if(!same(b)||selected>b.top()||selected<(b.reverse<0?0:-1))return false;
  held=b;gear=selected;touched=true;neutral=gear==0;
  return true;
 }
};
inline bool onPhone=false; // the phone is in use in a vehicle, see gameUi::Call
inline bool teleported=false; // set by game_ui.h, the manual gearbox goes on after a teleport
inline void wheelDrive(Entity v,bool driving,bool hand,float gas,float brake,bool split);
void update(bool focus,bool menuOpen,const VhPad& input,bool present,bool uiBlocked){
 if(focus&&!menuOpen&&!uiBlocked&&active.valid())chase::watchGame(input);
 static Resume resume,travel;
 static drift::PedalOverlap overlap;
 static bool away=false;
 static controls::Tap tap;
 static ShiftPad pad;
 static wheelIn::Gate gate;
 static wheelIn::GearWish wish;
 static int firstShift=0;
 const auto& wheel=wheelIn::drive;
 auto hit=[](binds::Action a){int k=binds::key(a);return k&&press(k)&&!onPhone;};
 bool toggle=(hit(binds::Toggle)|wheel.mode)&&!menuOpen;
 // Vodka mirrors physical X to controller X. Ignore that synthetic pad press.
 bool keyboardX=(keys::state('X')&0x8000)!=0;
 WORD buttons=keyboardX?WORD(input.buttons&~XINPUT_GAMEPAD_X):input.buttons;
 bool plus=hit(binds::PageUp)|hit(binds::NumUp)|hit(binds::Up)|wheel.up;
 bool minus=hit(binds::PageDown)|hit(binds::NumDown)|hit(binds::Down)|wheel.down;
 constexpr Id gameplay=0xB7CB1BED799F158EULL;
 bool playing=focus&&!(input.buttons&XINPUT_GAMEPAD_START)&&!(binds::capture<0&&(input.buttons&XINPUT_GAMEPAD_BACK));
 if(!addon::on.load())releaseFinal();
 if(uiBlocked){
  if(held.t)travel={held,gear};
  // Unlike Alt+Tab, a game menu ends the manual session and clears any
  // saved selection. No filters, automatic +1 request or camera in the shop.
  lend={};resume={};away=true;tap={};pad={};overlap={};until=0;wish={};firstShift=0;
  controls::set(0);controls::keyboard(false,false);
  chase::stop(true);
  if(held.t)release();
  dynamics({},false,false,false,input,present);
  return;
 }
 if(teleported&&!resume.car.t)resume=travel;
 travel={};teleported=false;
 if(playing&&nativeExists(gameplay)){
  bool nativeView=invoke<BOOL>(gameplay)!=FALSE;
  if(chase::handle>=0&&!chase::ownsView())chase::stop(true);
  playing=nativeView||chase::handle>=0||fpv::on();
 }
 Entity v{};
 if(focus&&getGameVersion()==1794606036U&&nativeExists(driverSeat))v=vehicle();
 if(focus)syncVehicle(v);
 bool driver=v.valid()&&invoke<Entity>(driverSeat,v,-1)==invoke<Entity>(player);
 if(focus)driveFinal(v,driver,finalDrive);
 if(driver&&playing&&!held.t&&!resume.car.t)repair(v);
 if(!focus||!playing){
  if(held.t){resume={held,gear};release();}
  away=true;tap={};pad={};overlap={};wish={};firstShift=0;
  dynamics({},false,false,false,input,present);controls::set(0);controls::keyboard(false,false);return;
 }
 if(away){toggle=plus=minus=false;tap.down=(buttons&binds::button(binds::PadToggle))!=0;away=false;}
 if(resume.car.t&&playing){
  Box b{};
  if(driver&&supported()&&inspect(v,b)&&resume.restoreSelection(b)){
   logLine("[RealDriversMod] Manual resumed");
  }
  resume={};
 }
 bool down=(buttons&binds::button(binds::PadToggle))!=0;
 bool allowed=playing&&driver&&!menuOpen;
 const bool pads=present||wheelIn::hats(); // the D-pad of the wheel counts as a controller
 toggle=toggle&&allowed;
 toggle|=tap.update(down,allowed&&pads,GetTickCount64());
 // Whoever shifts at the wheel wants to shift by hand. The press itself counts as well.
 if(wish.step(allowed&&wheelIn::frame.count,wheel.lever,wheel.up||wheel.down)&&!held.t&&!toggle){
  toggle=true;gate={};firstShift=int(wheel.up)-int(wheel.down);
  logLine("[RealDriversMod] Manual by paddle or gear lever");
 }
 {
  // Paddles, or a gear lever, which may be in neutral at the moment.
  const auto& set=wheelIn::binds;
  const bool canShift=wheel.active&&((set[wheelIn::ShiftUp].kind&&set[wheelIn::ShiftDown].kind)||(set[wheelIn::Gear1].kind&&set[wheelIn::Gear2].kind));
  const int change=lend.step(onPhone&&driver,canShift,held.t!=0,driver&&v==lendCar);
  if(change<0){
   lendCar=v;toggle=true;firstShift=0;
   logLine("[RealDriversMod] Phone in use, the automatic shifts");
  }else if(change>0){
   toggle=true;firstShift=0;gate={};
   logLine("[RealDriversMod] Back to manual after the phone");
  }else if(onPhone&&!canShift)toggle=false;
 }
 bool enabled=allowed&&held.t&&!toggle;
 int direction=pad.sample(pads,buttons,enabled);
 plus=enabled&&(plus||direction>0);
 minus=enabled&&(minus||direction<0);
 int clutchKey=binds::key(binds::Clutch);
 bool lb=playing&&driver&&held.t&&!menuOpen&&((pads&&(buttons&binds::button(binds::PadClutch)))||
  (wheel.active&&wheel.clutch)||(clutchKey&&!onPhone&&(keys::state(clutchKey)&0x8000)));

 bool hand=(!menuOpen&&(input.buttons&XINPUT_GAMEPAD_A))||(keys::state(VK_SPACE)&0x8000)||(wheel.active&&wheel.hand>.3f);
 float gas=(keys::state('W')&0x8000)?1.f:input.rightTrigger/255.f;
 float brake=(keys::state('S')&0x8000)?1.f:input.leftTrigger/255.f;
 if(wheel.active){gas=wheel.gas;brake=wheel.brake;}
 bool split=overlap.update(gas,brake,hand||!driver||!frontBrake||!driftEnabled(manualMode())||toggle);
 float rpm=0,limit=1,vehicleSpeed=0;
 if(toggle&&held.t){release();tell("Automatic");}
 else if(toggle||held.t){
  if(toggle&&!supported())tell("Incompatible transmission");
  else{
   Box b{};
   if(!driver){
    release();tell("Driver seat required");
   }else if(!inspect(v,b)){
    release();tell("Unsupported transmission");
   }else if(held.t&&(held.vehicle!=v||held.t!=b.t||held.ecs!=b.ecs||held.ratios!=b.ratios||held.control!=b.control||held.engine!=b.engine||held.count!=b.count||held.first!=b.first||held.reverse!=b.reverse)){
    release();tell("Vehicle changed · Automatic");
   }else{
    if(!held.t){held=b;until=0;logLine("[RealDriversMod] Manual selected");}
    split=split&&splitReady(held);
    vehicleSpeed=invoke<float>(speedId,v);
    int shift=int(plus)-int(minus);
    // The real gear is only known after the first step.
    if(touched&&firstShift){if(!shift)shift=firstShift;firstShift=0;}
    if(int lever=!touched?0:gate.delta(GetTickCount64(),wheel.lever,gear,held.top(),shift!=0);!shift)shift=lever;
    if(walking.step(held.reverse<0,lb,gas,brake,vehicleSpeed)){
     if(!handed)logLine("[RealDriversMod] Pushing back, the game has the pedals");
     if(!handOver(held,rpm,limit)){release();tell("Manual mode disabled");}
    }else if(handed=false;!drive(held,shift,vehicleSpeed,rpm,limit,lb,gas,brake,split)){
     release();tell("Manual mode disabled");
    }
   }
  }
 }
 dynamics(v,driver,playing,hand,input,present,gas,brake,split);
 wheelDrive(v,driver&&playing,hand,gas,brake,split);
 wheelIn::buttons(playing&&!menuOpen,driver,v);
 if(present&&playing&&!menuOpen)wheelIn::watchNitro(input,driver);
 static bool lastPedal=false;
 if(lastPedal!=pedal){logLine(pedal?"[RealDriversMod] Clutch down":"[RealDriversMod] Clutch released");lastPedal=pedal;}
 bool manualActive=held.t&&driver&&playing;
 bool filtered=controls::set(onPhone?0:controls::mask(menuOpen,manualActive,allowed&&pads,down&&!tap.armed)|
                             (allowed&&keyboardX&&(binds::key(binds::Toggle)=='X'||manualActive)?controls::padX:0));
 bool keyOk=controls::keyboard(menuOpen,manualActive&&!onPhone,allowed&&!onPhone);
 if(menuOpen&&!keyOk)blockGameInput(VH_BLOCK_KEYBOARD);
 if(onPhone){} // the phone is on screen there
 else if(held.t){
  if(hudEnabled(true))tach::show(rpm,limit,gear,held.top(),pedal,vehicleSpeed,hudSize,hudMph!=0);
  if(!keyOk||(!filtered&&present))drawText(!keyOk?"Keyboard filter inactive":"Controller filter inactive",.884f,.567f,.016f,0xFFB859FF,1);
 }
 else if(driver&&playing&&hudEnabled(false)){
  Box b{};int now=0;
  if(supported()&&inspect(v,b)&&gauge(b,rpm,limit,now))tach::show(rpm,limit,now,b.top(),false,invoke<float>(speedId,v),hudSize,hudMph!=0);
 }
 if(GetTickCount64()<until)drawText(note,.884f,held.t?.592f:.755f,.018f,0xFFFFFFFF,1);
}
}




