#pragma once
#include "wheel_drive.h"
// Uses the same channels of the car as the game: throttle, brake, steering (-1 to 1,
// left positive) and handbrake. They expire on their own, so the controller has the
// car back as soon as nothing is written.
namespace manual {
// The front wheels as the game simulates them. Speeds of the contact patch in the
// frame of the wheel: +0xb90 to the right, +0xb94 ahead. +0xbbc is the load in newton.
struct Front {bool ok=false;float slip=0,along=0,load=0;};
inline Front frontTires(){
 Front out;
 __try{
  float slip[2],angle[2],load[2];
  for(int i=0;i<2;++i){
   const auto w=effects::frontWheel[i].load();
   if(!pointer(w))return out;
   const float side=at<float>(w,0xb90),ahead=at<float>(w,0xb94);
   load[i]=at<float>(w,0xbbc);angle[i]=effects::wheelAngleOf(i,w,GetTickCount64())*57.29578f;
   if(!(fabsf(side)<150&&fabsf(ahead)<150&&fabsf(angle[i])<92&&load[i]>=0&&load[i]<100000))return out;
   slip[i]=wheelIn::slipAngle(side,ahead);
  }
  out.load=load[0]+load[1];
  // The loaded wheel decides, as it carries the side force.
  const float share=out.load>1?load[0]/out.load:.5f;
  out.slip=slip[0]*share+slip[1]*(1-share);
  // Left is positive for angles: the direction the front wheels really travel.
  out.along=(angle[0]-slip[0])*share+(angle[1]-slip[1])*(1-share);
  out.ok=true;
 }__except(EXCEPTION_EXECUTE_HANDLER){out={};}
 return out;
}
// Every tick of a drive with the wheel, to judge weaving and countersteer from data.
// One file next to the log, replaced after each load, at most about 20 minutes.
// Off unless RealDriversMod.ini has WheelRecord=1 in its [Debug] section.
namespace wheelRecord {
inline FILE* file=nullptr;
inline int rows=0;
inline bool failed=false;
inline void close(){if(file)fclose(file);file=nullptr;}
inline void row(uint64_t ms,float pos,float goal,float force,float self,float game,float steer,float road,float slip,float along,float slide,float settled,float blend,float yaw,float kmh,float gas,float brake,float hand,float bridge,float excess,float taken,float frontN,float side,float tail,float rpm,int spin,float straight,float rearSlip,float rearN,float rearAdd){
 static const bool wanted=GetPrivateProfileIntW(L"Debug",L"WheelRecord",0,binds::path)==1;
 if(!wanted||failed||rows>=60000)return;
 if(!file){
  wchar_t path[1024];wcscpy_s(path,binds::path);
  wchar_t* name=wcsrchr(path,L'\\');if(!name){failed=true;return;}
  name[1]=0;wcscat_s(path,L"RealDriversMod-wheel.csv");
  file=_wfsopen(path,L"w",_SH_DENYWR);
  if(!file){failed=true;return;}
  setvbuf(file,nullptr,_IOFBF,1<<15);
  fputs("ms,pos,goal,force,selfDeg,gameDeg,steerDeg,roadDeg,slipDeg,alongDeg,slide,assist,blend,yawDeg,kmh,gas,brake,hand,bridgeDeg,excessDeg,takenDeg,frontN,side,tail,rpm,rearKmh,straight,rearSlipDeg,rearN,rearAddN\n",file);
 }
 fprintf(file,"%llu,%.4f,%.4f,%.3f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.3f,%.2f,%.1f,%.1f,%.2f,%.2f,%.2f,%.2f,%.1f,%.2f,%.0f,%.3f,%.3f,%.0f,%d,%.2f,%.2f,%.0f,%.0f\n",static_cast<unsigned long long>(ms),pos,goal,force,self,game,steer,road,slip,along,slide,settled,blend,yaw,kmh,gas,brake,hand,bridge,excess,taken,frontN,side,tail,rpm,spin,straight,rearSlip,rearN,rearAdd);
 if(++rows>=60000)close();
}
}
// One line per loud vibration, to check what the mod takes for a hit and what for a sound.
inline void logLoud(uint64_t now,const rumble::Jolt& j,float gas,float rpm,float kmh,float slip){
 static float peak=0,jolt=0,rough=0,change=0;static uint64_t first=0,last=0;static int lines=0;
 const float v=rumble::loud.exchange(0);
 if(v>.2f){if(!first){first=now;peak=jolt=rough=change=0;}last=now;peak=std::max(peak,v);}
 if(!first)return;
 jolt=std::max(jolt,j.level);rough=std::max(rough,j.rough);change=std::max(change,j.change);
 if(now-last<120)return;
 if(lines<500){
  ++lines;const uint64_t pop=rumble::popAt.load();char line[260];
  sprintf_s(line,"[RealDriversMod] Loud vibration ms=%llu peak=%.2f jolt=%.2f load=%.2f accel=%.1f gas=%.2f rpm=%.0f kmh=%.0f slipDeg=%.1f popAgo=%lld",
   static_cast<unsigned long long>(last-first),peak,jolt,rough,change,gas,rpm,kmh,slip,pop?static_cast<long long>(now-pop):-1);logLine(line);
 }
 first=0;
}
// Returns whether the wheel may pull.
inline bool steerCar(Entity v,bool driving,bool hand,float gas,float brake,bool split){
 constexpr Id velocity=0x95BE623A0D24F67EULL,forward=0xA44F6468DBED263FULL;
 static wheelIn::AutoPedals pedals;
 static drift::Motion free,pure;
 static wheelIn::Quick quick;
 static Ptr driven=0;
 static ULONGLONG started=0;
 static int tries=0;
 static ULONGLONG report=0;
 static float slide=0,usualLoad=0,hold=1;
 static unsigned steps=0;
 static uint64_t steppedAt=0;
 static uint64_t slideAt=0;
 static rumble::Jolt jolt;
 const auto& in=wheelIn::drive;
 if(!in.active||!driving||!supported()||!nativeExists(velocity)||!nativeExists(forward)){driven=0;return false;}
 Box b=held;
 // Boats and aircraft have no gearbox and stay with the controller.
 if(!b.t&&!inspect(v,b))return false;
 const auto now=GetTickCount64();
 if(driven!=b.t){driven=b.t;pedals={};free={};pure={};quick={};started=0;slide=0;usualLoad=0;hold=1;jolt={};}
 auto precise=uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
 auto vel=invoke<Vector3>(velocity,v,FALSE),nose=invoke<Vector3>(forward,v);
 const float speed=invoke<float>(speedId,v),norm=std::hypot(nose.x,nose.y);
 const float ahead=vel.x*nose.x+vel.y*nose.y+vel.z*nose.z;
 if(!std::isfinite(ahead+speed+norm))return false;
 // Where the front wheels go when nobody steers. Same rules as with a released
 // stick, this is the point the force feedback pulls to. With drift physics it is the
 // drift steering alone, from the middle on. The controller also has the alignment of
 // the game below the drift threshold, the driver does not want that on the wheel.
 const int extra=physicsActive?extraLock:0;
 const float lock=1.f+.01f*extra,stock=drift::lockOwner.load()==b.t?drift::stockAngle.load():38.f;
 const auto scales=drift::steeringScales({b.t,b.engine,now},awdCaster,awdYaw);
 float natural=0,align=0,skid=0;
 const Front tires=frontTires();
 const float passed=std::min(.1f,float(precise-slideAt)*.001f);slideAt=precise;
 if(norm>.5f&&norm<1.1f){
  const float beta=drift::slideAngle(vel.x,vel.y,nose.x/norm,nose.y/norm,speed);
  free.update(b.t,precise,nose.x/norm,nose.y/norm,0,assist*scales.yaw,extra,beta,smoothMs,
              {trailGain,stock,ahead>0,driftStart,driftFull,scales.caster});
  pure.update(b.t,precise,nose.x/norm,nose.y/norm,0,wheelYaw*scales.yaw,extra,beta,0,
              {wheelTrail,stock,ahead>0,0,driftFull,scales.caster});
  // How much the steering assist has to say: nothing in a normal corner.
  skid=wheelIn::rise(2.f,8.f,fabsf(beta))*wheelIn::rise(2.f,6.f,ahead);
  // At walking pace the nose always points away from the travel of a turning car.
  natural=pure.demand*std::max(free.blend,wheelIn::rise(2.f,6.f,ahead));
  if(now-drift::gameAlignStamp.load()<=200)align=drift::gameAlign.load();
  else if(ahead>0)align=std::clamp(-beta,-15.f,15.f)/stock;
 }else {free={};pure={};}
 // Without drift physics the car stays stock, with the alignment of the game.
 const float blend=physicsActive?1.f:0.f,sliding=physicsActive?free.blend:0.f;
 slide=std::max(std::min(sliding,slide+5.f*passed),slide-1.5f*passed);
 const float ratio=wheelRatio*.01f,center=1.f-wheelCenter*.01f;
 auto& f=wheelIn::order;
 // v0.1.0: the wheel steers from the hands-off angle, which moves with the car. Around it the
 // steering is fine, see around. In a slide the quick part of the hands-off angle is added, see Quick.
 // Direct has neither. Only the hands and the motor turn the front wheels.
 const float self=align+(natural-align)*blend,target=std::clamp(self,-lock,lock);
 // FFB Model: Tire Force and Direct Assist couple the front wheels to the wheel, v0.1.0 keeps
 // the state of 0.18.29. Tire Force needs the hook of the physics step. Without it the
 // force of Direct Assist takes over, better than a dead wheel.
 const bool direct=ffbModel!=savedModel,real=ffbModel==tireModel&&(drift::ready.load()&32)&&!(drift::fault.load()&32);
 const wheelIn::Road road{lock*stock,center,ratio,0,1,direct};
 const float goal=road.turnFor(target/lock);
 const bool grounded=!nativeExists(onWheels)||invoke<BOOL>(onWheels,v);
 const float drifting=physicsActive&&grounded&&ahead>0?std::max(slide,skid):0.f;
 const float power=ffbStrength*.01f;
 static float bridge=0,drift=0;
 bridge+=std::clamp(drifting-bridge,-3.f*passed,10.f*passed);
 // A wheel in the air for a moment must not switch the force off and on.
 if(physicsActive)drift+=std::clamp(drifting-drift,-3.f*passed,5.f*passed);else drift=0;
 const float caught=quick.step(passed,road.neutral(goal),road.degrees(in.steer,goal));
 const float missing=!direct&&wheelIn::motorOpen&&ffbStrength>0?bridge*caught/stock:0.f;
 const float own=road.degrees(in.steer,goal)/stock+missing;
 drift::WheelSteer order{b.t,b.engine,now,own,lock,direct,center,ratio};
 const float steer=order.total();
 // With Tire Force the wheel rests where the front wheels really travel.
 f.tires=real;f.caster=wheelCaster*.01f;f.loss=underLoss*.01f;f.selfCenter=selfCenter*.01f;
 f.goal=real?road.turnFor(std::clamp((road.degrees(in.steer,0)+drift::rackSlip.load())/road.lock,-1.f,1.f)):goal;
 // Side force follows the load: more under braking, none in the air.
 float weight=grounded?1.f:.3f;
 if(tires.ok&&tires.load>=0){
  if(speed>2&&tires.load>1000)usualLoad+=usualLoad>0?(tires.load-usualLoad)*passed/8:tires.load;
  if(usualLoad>0)weight=std::clamp(tires.load/usualLoad,0.f,1.6f);
 }
 // Understeer makes the wheel light. At walking pace the slip says nothing.
 const float firm=tires.ok?1+(wheelIn::bite(tires.slip)-1)*wheelIn::rise(3.f,7.f,fabsf(speed)):1.f;
 hold+=(firm-hold)*-std::expm1(-passed/.05f);
 f.weight=wheelIn::rise(1.f,5.f,fabsf(speed))*weight*hold;
 f.lock=lock*stock;f.center=center;f.ratio=ratio;f.direct=direct;
 f.slide=drift;f.share=wheelIn::sideShare(speed);
 f.strength=ffbStrength*.01f;f.damping=ffbDamping*.01f*(real?1.f:1+(.4f+1.4f*std::clamp((fabsf(speed)-12.f)/28.f,0.f,1.f)));f.invert=ffbInvert!=0;
 f.shake=wheelShake*.01f;f.lead=wheelLead*.001f;f.pop=rumble::soundGain(wheelPop);
 // Without a motor on the wheel the vibration stays on the controller.
 rumble::wanted=(wheelShake>0||rumble::soundGain(wheelPop)>0)&&ffbStrength>0&&wheelIn::motorOpen?now:0;
 f.stamp=now;
 // The steering wheel in the car shows the turn of the real one.
 effects::ownTurn=in.steer;effects::ownTime=now;
 // The game starts the engine from its own throttle control, not from the channel.
 const float rpm=at<float>(b.engine,0x34)*9.5492966f;
 {const float move[3]={vel.x,vel.y,vel.z};rumble::jolt=jolt.step(passed,move,tires.ok?tires.load:0,tires.ok?usualLoad:0);}
 logLoud(now,jolt,gas,rpm,ahead*3.6f,tires.slip);
 // Once per seat in any case, a running engine ignores it.
 if(gas>.1f&&(!started||!(rpm>300))&&now-started>1500){
  constexpr Id engineOn=0x3465D18749B305EBULL,setControl=0x045C4FA1175DA798ULL;
  tries=started&&now-started<4000?tries+1:0;started=now;
  // First with the usual start, then at once.
  if(nativeExists(engineOn))invoke<void>(engineOn,v,TRUE,BOOL(tries>0),FALSE);
  if(nativeExists(setControl))invoke<BOOL>(setControl,0,wheelIn::joaat("INPUT_VEH_ACCELERATE"),gas);
  char line[110];sprintf_s(line,"[RealDriversMod] Engine start from the wheel rpm=%.0f try=%d",rpm,tries+1);logLine(line);
 }
 // The steering hook belongs to the driving hooks, which also run without drift physics.
 if(!held.t&&!physicsActive)motor::publish(base,0);
 drift::submitWheel(order);
 __try{
  if(component(0x4ec2d10,b.ecs)!=b.control)return false;
  auto write=reinterpret_cast<WritePedal>(base+0x5299a50);
  auto channel=[&](U name,float value){float cell[2]={value,0};write(b.control,Id(name)<<32,cell,1,80);};
  // Zero lets the game align the car like with a released stick, the hook adds the
  // wheel. Without a working hook the channel has to steer.
  if(const auto n=drift::wheelSteps.load();n!=steps){steps=n;steppedAt=now;}
  channel(wheelIn::joaat("steering"),now-steppedAt<=250?0.f:std::clamp(steer,-1.f,1.f));
  if(hand)channel(wheelIn::joaat("handbrake"),std::clamp(in.hand,.3f,1.f));
  if(!held.t){
   pedals.update(now,gas,brake,ahead);
   channel(wheelIn::joaat("throttle"),pedals.throttle);
   channel(wheelIn::joaat("brake"),split?0.f:pedals.brake);
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){logLine("[RealDriversMod] Wheel input stopped by an error");wheelIn::drive.active=false;return false;}
 wheelIn::report(in.gas,in.brake,in.hand>.3f?in.hand:0.f);
 wheelRecord::row(precise,in.steer,f.goal.load(),wheelIn::motorLevel.load(),self*stock,align*stock,steer*stock,effects::roadAngle.load()*57.29578f,tires.slip,tires.along,slide,drift*power,sliding,free.yaw*57.29578f,ahead*3.6f,gas,brake,in.hand,missing*stock,drift::yawExcess.load()*57.29578f,drift::yawTaken.exchange(0)*57.29578f,drift::rackForce.load(),drift::rackSide.load(),drift::rackTail.load(),at<float>(b.engine,0x34)*9.5492966f,drift::rearSpin.load(),physicsActive?drift::straightShare.load():0.f,drift::rearSlipDeg.load(),drift::rearForce.load(),physicsActive?drift::rearAdded.load():0.f);
if(now>=report){
  report=now+3000;
  char line[1000];sprintf_s(line,"[RealDriversMod] Wheel pos=%.2f goal=%.2f force=%.2f motor=%d sends=%u errors=%u steer=%.2f natural=%.2f stockDeg=%.1f roadDeg=%.1f wheelSteps=%u ready=%u gas=%.2f brake=%.2f clutch=%d hand=%.2f lever=%d gear=%d reverse=%d kmh=%.0f physics=%d rpm=%.0f target=%.2f slide=%.2f tires=%d slipDeg=%.1f alongDeg=%.1f load=%.0f usual=%.0f weight=%.2f align=%.3f model=%d real=%d frontN=%.0f usualN=%.0f side=%.2f tail=%.2f tireSteps=%u tireRejects=%u shake=%.2f/%.2f frames=%u active=%u lent=%u shakeTop=%.2f pops=%u",
   in.steer,f.goal.load(),wheelIn::motorLevel.load(),int(wheelIn::motorOpen.load()),wheelIn::motorSends.load(),wheelIn::motorErrors.load(),steer,natural,stock,effects::roadAngle.load()*57.29578f,drift::wheelSteps.load(),drift::ready.load(),gas,brake,int(in.clutch),in.hand,in.lever,held.t?gear:0,int(pedals.reverse),ahead*3.6f,int(physicsActive),rpm,target,slide,int(tires.ok),tires.slip,tires.along,tires.load,usualLoad,f.weight.load(),align,ffbModel,int(real),drift::rackForce.load(),drift::rackUsual.load(),drift::rackSide.load(),drift::rackTail.load(),drift::rackSteps.load(),drift::rackRejects.load(),rumble::strong.load(),rumble::light.load(),rumble::frames.load(),rumble::seen.load(),rumble::lent.load(),rumble::top.exchange(0),rumble::pops.load());logLine(line);
 }
 return ffbStrength>0;
}
inline void wheelDrive(Entity v,bool driving,bool hand,float gas,float brake,bool split){
 // Written once per tick. A short gap would let the device thread start the force
 // again from zero.
 wheelIn::order.on=steerCar(v,driving,hand,gas,brake,split);
}
}
