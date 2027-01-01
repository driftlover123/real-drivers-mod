#pragma once
#include <algorithm>
#include <atomic>
#include "balance.h"
#include "wheel_logic.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <immintrin.h>
// Four-wheel layout from Kerosene src/drivetrain_wheelbrake.h (MIT).
// Steering entry and simulation fields documented by kipavy/gta6-wheel,
// docs/research/research-phase15.md and research-phase2.md for 1.0.2.1.
namespace drift {
using P=uintptr_t;
constexpr int gripMost=150; // percent, highest set grip
struct Request {
 P box=0,engine=0;
 uint64_t stamp=0;
 int lock=0;
 float speed=0;
 float blend=0,demand=0,recovery=0;
 int loss=0,grip=gripMost+1,lockLoss=0; // above gripMost: grip of the game
 bool frontOnly=false;
 float pressure=0;
 int visual=0,layout=0;
 float yawBrake=0,yawLimit=0,yawInertia=0,straight=0,yawWanted=0,rearHold=0; // see YawDamper, rearHold
 int inertia=0,kickPower=0;unsigned kick=0;float kickSpeed=0,kickTop=0; // see driveline
 bool tuneTires()const{return grip<=gripMost||loss||lockLoss;}
};
inline std::atomic<unsigned> visualFrames{0};
inline std::atomic<float> modelScale{0},wheelDeg{0},visualDeg{0};
inline float displayScale(float factor,float radians,int percent){
 float a=fabsf(radians);
 if(percent<=0||percent>150||!(fabsf(factor)>.01f&&fabsf(factor)<=2.f&&a<=1.56f))return factor;
 return copysignf(std::min(percent*.01f,1.55334f/std::max(.01f,a)),factor);
}
// One value from the script thread for the physics and drawing threads. Many threads read at the
// same time, and none may miss it: a single miss showed the front wheels at the game's own,
// smaller angle for one frame. So nobody waits and nobody is turned away. A copy only counts
// when its slot cannot have been written again meanwhile.
template<class T> class Latest {
 static_assert(std::is_trivially_copyable_v<T>);
 static constexpr size_t words=(sizeof(T)+7)/8;
 std::atomic<uint64_t> slot[4][words]{};
 std::atomic<uint32_t> turn{0};
 std::atomic_flag writing=ATOMIC_FLAG_INIT;
public:
 void put(const T& value){
  uint64_t raw[words]{};memcpy(raw,&value,sizeof value);
  while(writing.test_and_set(std::memory_order_acquire))_mm_pause();
  const uint32_t next=turn.load(std::memory_order_relaxed)+1;
  std::atomic_thread_fence(std::memory_order_seq_cst);
  for(size_t i=0;i<words;++i)slot[next&3][i].store(raw[i],std::memory_order_relaxed);
  turn.store(next,std::memory_order_release);
  writing.clear(std::memory_order_release);
 }
 bool get(T& value)const{
  for(int tries=0;tries<100;++tries){
   uint64_t raw[words];
   const uint32_t now=turn.load(std::memory_order_acquire);
   for(size_t i=0;i<words;++i)raw[i]=slot[now&3][i].load(std::memory_order_relaxed);
   std::atomic_thread_fence(std::memory_order_seq_cst);
   if(turn.load(std::memory_order_relaxed)-now<3){memcpy(&value,raw,sizeof value);return true;}
  }
  return false;
 }
};
// The stamp may be newer than now, when it was written after the reader took the time.
inline bool fresh(uint64_t now,uint64_t stamp,int64_t limit){return int64_t(now-stamp)<=limit;}
constexpr int64_t visualHold=400; // ms, a short hitch must not turn the wheels on screen
inline Latest<Request> latest;
inline std::atomic<bool> enabled{false};
inline std::atomic<P> lockOwner{0};
inline std::atomic<float> stockAngle{0};
inline float roadDegrees(float lock){
 if(lock>=.15f&&lock<=1.55f)return lock*57.29578f;
 if(lock>=9.f&&lock<=89.f)return lock;
 return 0;
}
inline std::atomic<P> wheelInfo[4]{},rearOwner{0};
// The game stops the front wheels at twice the stock lock, so Steering Lock had no effect
// beyond +100%. This is the wider stop in radians. scale: turn of this wheel per steering
// angle. No wheel gets past 88 degrees by it, and the stop is never below the one of the game.
constexpr uintptr_t limitRva=0x5136066;
inline std::atomic<unsigned> limitFrames{0};
inline float widerStop(float stop,float scale){
 if(!(stop>.1f&&stop<3.2f)||!(scale>.2f&&scale<3))return stop;
 return std::max(stop,std::min(stop*1.1f,1.5359f/scale));
}
inline std::atomic<uint64_t> seen{0};
inline bool visualAllowed(P wheel,const Request& r,uint64_t now){
 return r.visual>0&&r.box&&r.box==rearOwner&&fresh(now,seen.load(),visualHold)&&
        wheel&&(wheel==wheelInfo[0]||wheel==wheelInfo[1]);
}
inline std::atomic<unsigned> assisted{0},gripFrames{0},recovered{0},contacts{0};
inline std::atomic<unsigned> rearSlip{0},rearLong{0},rearLat{0};
inline std::atomic<unsigned> frontFrames{0},frontClips{0};
inline std::atomic<P> brakeOwner{0};
inline std::atomic<uint64_t> brakeStamp{0};
inline bool canSplit(P box,uint64_t now){
 return box&&brakeOwner.load()==box&&now-brakeStamp.load()<=95;
}
inline std::atomic<unsigned> brakes{0},turns{0},ready{0},fault{0};
inline void submit(Request r){
 if(!r.box)enabled=false;
 latest.put(r);enabled=r.box!=0;
}
inline bool read(Request& r,uint64_t now,int64_t limit=95){
 return enabled.load()&&latest.get(r)&&r.stamp&&fresh(now,r.stamp,limit)&&r.box&&r.engine;
}
// Steering from a wheel, with and without drift physics. All values are shares of the
// stock lock. own is the hand of the driver. self is what a controller car steers
// without any input: the game's own alignment, blended into the drift steering. The
// wheel is pulled to exactly that position. settled is self as a motor can follow it.
// What is newer than that acts directly, so the delay of game and motor is no gap.
struct WheelSteer {
 P box=0,engine=0;uint64_t stamp=0;float own=0,lock=1;
 bool direct=false;float center=1,ratio=1;
 // The turn of the wheel. In a slide steerCar adds what the motor has not caught up yet.
 float total()const{return std::clamp(own,-lock,lock);}
 // The fixed linkage takes the newest reading of the wheel, not the one of the last
 // script tick. That saves up to a tick of delay and the steps between two ticks.
 float total(float turn,bool fresh)const{return direct&&fresh?lock*wheelIn::curved(turn*ratio,center):total();}
};
// Looks ahead by the speed of the wheel, to make up for the delay of the game and the picture.
// Without movement it adds nothing. At most a tenth of the way to full lock.
struct Lead {
 float last=0,speed=0;bool known=false;
 float step(float dt,float turn,float seconds){
  if(!(dt>0&&dt<.1f)||!std::isfinite(turn+seconds)){*this={};return 0;}
  if(known)speed+=((turn-last)/dt-speed)*-std::expm1(-dt/.012f);
  last=turn;known=true;
  return std::clamp(speed*std::clamp(seconds,0.f,.1f),-.1f,.1f);
 }
};
inline std::atomic<float> liveLead{0};
// Written by the device thread, about 250 times a second.
inline std::atomic<float> liveTurn{0};
inline std::atomic<uint64_t> liveTurnAt{0};
// The front tires of the last physics step, for the force of the wheel. rackForce is the
// side force of both in newton as the game applies it, positive to the right.
inline std::atomic<float> rackSide{0},rackTail{0},rackSlip{0},rackTurn{0},rackSpeed{0},rackForce{0},rackUsual{0};
inline std::atomic<uint64_t> rackAt{0};
inline std::atomic<unsigned> rackSteps{0},rackRejects{0};
inline wheelIn::Tires rackNow(uint64_t now){
 if(now-rackAt.load()>150)return {};
 return {rackSide,rackTail,rackSlip,rackTurn,rackSpeed};
}
// What the yaw damper does. The script thread reads and clears yawTaken.
inline std::atomic<unsigned> yawSteps{0},yawRejects{0};
inline std::atomic<float> yawRate{0},yawExcess{0},yawTaken{0},yawMass{0},yawInertiaZ{0},yawEffect{0},straightShare{0};
// The game's alignment of the last physics step while the wheel drives.
inline std::atomic<float> gameAlign{0};
inline std::atomic<uint64_t> gameAlignStamp{0};
inline Latest<WheelSteer> wheelOrder;
inline std::atomic<unsigned> wheelSteps{0};
inline void submitWheel(WheelSteer w){
 wheelOrder.put(w);
}
inline bool readWheel(WheelSteer& w,uint64_t now){
 return wheelOrder.get(w)&&w.box&&w.engine&&fresh(now,w.stamp,95)&&std::isfinite(w.own+w.lock);
}
template<class T> inline T& field(P p,int offset){return *reinterpret_cast<T*>(p+offset);}
inline bool ptr(P p){return p>=65536&&p<0x800000000000ULL&&!(p&7);}
inline bool owner(P body,const Request& r){
 return ptr(body)&&field<P>(body,0x2a8)==r.box&&field<P>(body,0x2a0)==r.engine;
}
// Reads the front tires right after the game has applied their forces. fixed + 0x2e8 holds
// the wheels, body + 0x30 the force of each tire in newton: to the right, then ahead.
inline bool sampleTires(P fixed,P body,float dt){
 static P last=0;static float usual=0;
 if(field<int>(fixed,0x64)!=4)return false;
 float force=0,side=0,ahead=0,load=0;
 for(int i=0;i<2;++i){
  const P w=field<P>(fixed,0x2e8+8*i);
  if(!ptr(w))return false;
  const float n=field<float>(w,0xbbc),f=field<float>(body,0x30+16*i),s=field<float>(w,0xb90),a=field<float>(w,0xb94);
  if(!(n>=0&&n<100000&&fabsf(f)<200000&&fabsf(s)<150&&fabsf(a)<150))return false;
  // A wheel in the air keeps its last force in memory.
  const float share=n>1?n:.001f;
  force+=n>1?f:0;side+=s*share;ahead+=a*share;load+=share;
 }
 side/=load;ahead/=load;
 if(last!=body){last=body;usual=0;}
 if(load>1000)usual+=usual>0?(load-usual)*std::min(1.f,dt/8):load;
 const auto t=wheelIn::tiresOf(force,side,ahead,usual);
 rackSide=t.side;rackTail=t.tail;rackSlip=t.slip;rackSpeed=t.speed;rackTurn=liveTurn.load();
 rackForce=force;rackUsual=usual;
 return true;
}
// Under power the rear tires lose side stiffness to the drive slip. Then the front holds more
// per degree than the rear, and the car swings by itself at speed. This is the missing part of
// the side force at the rear axle in newton, positive to the left. share: 1 is 100%.
inline std::atomic<float> rearSlipDeg{0},rearForce{0},rearAdded{0};
inline std::atomic<unsigned> rearRejects{0};
inline float rearHold(P fixed,P body,float mass,float share){
 rearAdded=0;
 if(field<int>(fixed,0x64)!=4)return 0;
 float force=0,side=0,ahead=0,load=0;
 for(int i=2;i<4;++i){
  const P w=field<P>(fixed,0x2e8+8*i);
  if(!ptr(w)){rearRejects.fetch_add(1,std::memory_order_relaxed);return 0;}
  const float n=field<float>(w,0xbbc),f=field<float>(body,0x30+16*i),s=field<float>(w,0xb90),a=field<float>(w,0xb94);
  if(!(n>=0&&n<100000&&fabsf(f)<200000&&fabsf(s)<150&&fabsf(a)<150)){rearRejects.fetch_add(1,std::memory_order_relaxed);return 0;}
  if(n>1){force+=f;side+=s*n;ahead+=a*n;load+=n;}
 }
 // Not without most of the weight on the axle, and never backward.
 if(!(load>.15f*mass*9.81f)||!(ahead>3*load))return 0;
 const float slip=wheelIn::slipAngle(side/load,ahead/load);
 rearSlipDeg=slip;rearForce=force;
 // The tire has to push against the slide already. Else this is a bump, or bad data.
 if(!(force*slip<0))return 0;
 const float stiff=1.3f*mass*share,most=2.8f*mass;
 const float add=most*std::tanh(stiff*slip/most);
 rearAdded=add;
 return add;
}
inline bool mixSteering(const Request& r,float& input,float& nativeAssist){
 if(!(r.blend>0&&r.blend<=1)||!std::isfinite(r.demand))return false;
 input=r.blend==1?r.demand:input+(r.demand-input)*r.blend;
 nativeAssist*=1.f-r.blend;
 return true;
}
inline std::atomic<unsigned> driveFrames{0},shaftFrames{0};
inline bool wheelSet(P fixed,P body,const Request& r,P (&wheels)[4],float (&radius)[4]){
 if(!ptr(fixed)||!owner(body,r)||field<int>(fixed,0x64)!=4||
    r.lock<0||r.lock>100||!(r.speed>=0&&r.speed<200))return false;
 for(int i=0;i<4;i++){
  P info=field<P>(fixed,0x2e8+8*i),p=field<P>(body,0x1270+8*i);
  if(!ptr(info)||!ptr(p)||field<P>(info,0x1188)!=p)return false;
  for(int j=0;j<i;j++)if(wheels[j]==p)return false;
  wheels[i]=p;radius[i]=field<float>(info,0x1290);
  if(!(radius[i]>.05f&&radius[i]<4&&field<float>(p,0)>.00001f&&field<float>(p,0)<1.e6f&&
    fabsf(field<float>(p,0x14))<5000&&fabsf(field<float>(p,12))<5000&&fabsf(field<float>(p,16))<5000))return false;
 }
 return true;
}
inline std::atomic<unsigned> groupFrames{0},groupRejects{0},loadedFrames{0};
inline std::atomic<int> frontBefore{-1},frontAfter{-1},groupsSeen{0};
inline float frontShare(int layout){return layout==1?1.f:layout==2?0.f:.5f;}
// The two torque producers meet before the differential solver. Map each
// wheel to its actual solver group. Never assume group order.
inline std::atomic<unsigned> setupFrames{0},setupRejects{0};
inline std::atomic<int> diffMask{-1},nativeFront{-1},frontSpin{0},rearSpin{0};
inline std::atomic<unsigned> weightFrames{0},weightRejects{0};
// The main driving path rebuilds normalized wheel weights each physics tick.
// Change only that tick's output (+8), never the input at +4 or part flags.
inline std::atomic<P> stockAwdBox{0};
inline std::atomic<uint64_t> stockAwdStamp{0};
struct SteeringScales {float caster=1.f,yaw=1.f;bool awd=false;};
inline SteeringScales steeringScales(const Request& r,int caster,int yaw){
 bool awd=r.layout==3||(!r.layout&&r.box&&stockAwdBox.load()==r.box&&r.stamp-stockAwdStamp.load()<=300);
 return awd?SteeringScales{caster*.01f,yaw*.01f,true}:SteeringScales{};
}
// The game marks the wheels that a car drives from the factory. Without a marked wheel that
// has a share it takes the engine off the wheels: a front wheel drive car set to RWD stands
// still. Its traction control and wheel speed also look at marked wheels only, which matters
// for AWD. So every wheel with a share gets the mark while the chosen layout is active.
constexpr int drivenFlags=0x1198;
constexpr unsigned char drivenMark=0x10;
struct DrivenWheels {
 P info[4]{},wheel[4]{},box=0;
 int layout=0;
 unsigned ours=0; // wheels with a mark that the car does not have from the factory
 static unsigned wanted(int layout){return layout==1?3u:layout==2?12u:layout==3?15u:0u;}
 void sync(P fixed,const P (&wheels)[4],const Request& r){
  if(box!=r.box||layout!=r.layout)release();
  const unsigned want=wanted(r.layout);
  if(!want)return;
  box=r.box;layout=r.layout;
  for(int i=0;i<4;++i)if(want>>i&1){
   const P part=field<P>(fixed,0x2e8+8*i);
   auto& flags=field<unsigned char>(part,drivenFlags);
   // A repair or a new tire can bring another part, with or without a copy of our mark.
   if(!(flags&drivenMark)){flags|=drivenMark;ours|=1u<<i;}
   if(ours>>i&1){info[i]=part;wheel[i]=wheels[i];}
  }
 }
 // The car may be gone. Its wheel still has to belong to the part.
 void release(){
  const unsigned had=ours;
  box=0;layout=0;ours=0;
  for(int i=0;i<4;++i)if(had>>i&1)__try{
   if(field<P>(info[i],0x1188)==wheel[i])field<unsigned char>(info[i],drivenFlags)&=(unsigned char)~drivenMark;
  }__except(EXCEPTION_EXECUTE_HANDLER){}
 }
};
inline DrivenWheels drivenWheels;
inline std::atomic_flag drivenBusy=ATOMIC_FLAG_INIT;
inline std::atomic<unsigned> drivenOurs{0};
inline std::atomic<int> drivenLayout{0};
inline std::atomic<P> drivenBox{0};
inline std::atomic<uint64_t> drivenSeen{0};
inline bool routeWeights(P fixed,P body,const Request& r){
 P wheels[4]{};float radius[4]{};
 if(r.layout<0||r.layout>3||!wheelSet(fixed,body,r,wheels,radius))return false;
 float sum=0,front=0;
 for(int i=0;i<4;i++){
  float w=field<float>(wheels[i],8);
  if(!(w>=0&&w<=1.01f))return false;
  sum+=w;
  if(i<2)front+=w;
 }
 if(!(sum>.98f&&sum<1.02f))return false;
 // Sample the original split before applying any requested layout.
 stockAwdStamp=r.stamp;
 stockAwdBox=(front>.0001f&&sum-front>.0001f)?r.box:0;
 if(!r.layout)return false;
 nativeFront=int(.5f+100*front/sum);
 float share=frontShare(r.layout);
 for(int i=0;i<4;i++)field<float>(wheels[i],8)=.5f*(i<2?share:1-share);
 return true;
}
inline bool routeGroups(P body,const Request& r,bool setup=false){
 if(!owner(body,r)||r.layout<1||r.layout>3)return false;
 int n=field<int>(body,0x6c4);
 groupsSeen=n;
 if(n<2||n>4)return false;
 int id[4]{},members[4]{},axle[4]{};
 for(int i=0;i<4;i++){
  int g=field<int>(body,0x1320+4*i);
  if(g<0||g>=n||(members[g]&&axle[g]!=i/2))return false;
  id[i]=g;members[g]++;axle[g]=i/2;
 }
 // At entry this is a fresh, stack-local solver copy. Set weights before
 // the game derives enabled differentials. Do not edit the wheel objects.
 if(setup){
  float sum=0,frontWeight=0;
  for(int g=0;g<n;g++){
   float w=field<float>(body,0x6d8+0x70*g);
   if(!members[g]||!(w>=0&&w<=1.01f))return false;
   sum+=w;
   if(!axle[g])frontWeight+=w;
  }
  if(!(sum>.98f&&sum<1.02f))return false;
  nativeFront=int(.5f+100*frontWeight/sum);
  float share=frontShare(r.layout);
  for(int g=0;g<n;g++)
   field<float>(body,0x6d8+0x70*g)=.5f*members[g]*(axle[g]?1-share:share);
  return true;
 }
 float input[4]{},output[4]{},total=0,front=0;
 for(int g=0;g<n;g++){
  if(!members[g])return false;
  input[g]=field<float>(body,0x6fc+0x70*g);
  if(!(fabsf(input[g])<1.e7f))return false;
  total+=fabsf(input[g]);
  if(!axle[g])front+=fabsf(input[g]);
 }
 float share=frontShare(r.layout);
 for(int i=0;i<2;i++){
  int a=id[i],b=id[i+2];
  float sum=input[a]/members[a]+input[b]/members[b];
  output[a]+=share*sum;output[b]+=(1-share)*sum;
 }
 float delivered=0,frontOut=0;
 for(int g=0;g<n;g++){
  if(!(fabsf(output[g])<1.e7f))return false;
  delivered+=fabsf(output[g]);
  if(!axle[g])frontOut+=fabsf(output[g]);
 }
 for(int g=0;g<n;g++)field<float>(body,0x6fc+0x70*g)=output[g];
 if(total>1.f&&delivered>1.f){
  frontBefore=int(.5f+100*front/total);frontAfter=int(.5f+100*frontOut/delivered);
  loadedFrames++;
 }
 return true;
}
inline std::atomic<unsigned> lineSteps{0},lineRejects{0},kickSteps{0};
inline std::atomic<float> lineEngine{0},lineWheels{0},lineAdded{0},kickTorque{0};
// Runs after the game has worked out engine torque and inertia of this physics step and
// before it solves wheel speed and tires together. body+4 is the inertia of the engine at
// the wheels, body+0x6d4 that of the wheels in a group.
// Engine Inertia: more inertia at the driven wheels, against a change of their slip only. The
// torque that carries it along with the car is added, so the car itself gets no slower. The
// tires hold the wheels at the speed of the car, there only the delay of the torque is felt.
inline bool driveline(P fixed,P body,const Request& r,Driveline& state,uint64_t now){
 const int n=field<int>(body,0x6c4);
 float& engine=field<float>(body,4);
 const float signedRatio=field<float>(r.box,0x84),ratio=fabsf(signedRatio),dt=field<float>(fixed,0x48);
 if(n<1||n>4||!(engine>=0&&engine<20000)||!(ratio<1000)||!(dt>0&&dt<.1f))return false;
 float wheels=0,speed=0,share=0,raw=0;
 for(int g=0;g<n;g++){
  const float w=field<float>(body,0x6d8+0x70*g),own=field<float>(body,0x6d4+0x70*g),omega=field<float>(body,0x6e4+0x70*g),t=field<float>(body,0x6fc+0x70*g);
  if(!(w>=0&&w<=1.01f)||!(own>=0&&own<2000)||!(fabsf(omega)<2000)||!(fabsf(t)<1.e6f))return false;
  if(w>0){wheels+=own;speed+=w*omega;share+=w;raw+=t;}
 }
 if(!(share>.5f&&share<1.02f))return false;
 lineEngine=engine;lineWheels=wheels;
 // Speed of the road at the wheels, without the slip.
 float rolling=0;int good=0;
 if(field<int>(fixed,0x64)==4)for(int i=0;i<4;++i){
  const P info=field<P>(fixed,0x2e8+8*i);
  if(!ptr(info))continue;
  const float radius=field<float>(info,0x1290),along=field<float>(info,0xb94);
  if(radius>.05f&&radius<4&&fabsf(along)<200){rolling+=along/radius;++good;}
 }
 const float carry=good==4?state.road.step(r.box,rolling/4,dt):0;
 // An open clutch has no engine at the wheels, and no torque to give.
 const bool closed=engine>0&&ratio>.01f&&!field<unsigned char>(r.box,0x6c);
 const float extra=.01f*std::clamp(r.inertia,0,400),plain=engine+wheels;
 const float shaft=fabsf(speed/share)*ratio;
 float torque=state.kick.step(r.box,now,r.kick,r.kickSpeed,r.kickTop,closed?r.kickPower:0,closed?plain/(ratio*ratio):0,shaft,dt);
 torque=closed?std::min(torque*ratio,16000.f):0;
 const bool kicking=torque>0;
 if(kicking){kickTorque=torque;kickSteps.fetch_add(1,std::memory_order_relaxed);}
 // The kick has to spin the wheels up. After that the inertia keeps them spinning.
 const float added=kicking?0:extra*(closed?std::max(20.f,plain):wheels);
 if(closed){
  const float late=state.lag.step(r.box,now,raw/ratio,.1f*extra,dt,kicking||!r.inertia)*ratio;
  torque+=late-raw+added*carry*(signedRatio<0?-1.f:1.f);
  for(int g=0;g<n;g++)field<float>(body,0x6fc+0x70*g)+=torque*field<float>(body,0x6d8+0x70*g)/share;
 }else state.lag={};
 lineAdded=added;
 engine+=added;
 lineSteps.fetch_add(1,std::memory_order_relaxed);
 return true;
}
inline bool shaftSpeed(P fixed,P body,const Request& r,float ratio,unsigned count,float& shaft,float& radii){
 P w[4]{};float radius[4]{};
 if(r.layout<1||r.layout>3||count<1||count>4||!(fabsf(ratio)<500)||!wheelSet(fixed,body,r,w,radius))return false;
 float front=frontShare(r.layout),omega=0,mean=0;
 for(int i=0;i<4;i++){
  float weight=.5f*(i<2?front:1-front);
  omega+=weight*field<float>(w[i],20);
  mean+=weight*radius[i];
 }
 shaft=omega*ratio;radii=mean*count;
 return true;
}
// Preserve signed angular impulse on each side, even with unequal wheel inertia.
// Only the transient drive increment changes. Brake impulse at +16 stays native.
inline bool routeDrive(const P (&w)[4],int layout){
 if(layout<1||layout>3)return false;
 float front=frontShare(layout),out[4]{};
 for(int i=0;i<2;i++){
  float a=field<float>(w[i],0),b=field<float>(w[i+2],0);
  float sum=a*field<float>(w[i],12)+b*field<float>(w[i+2],12);
  out[i]=sum*front/a;out[i+2]=sum*(1-front)/b;
  if(!(fabsf(out[i])<5000&&fabsf(out[i+2])<5000))return false;
 }
 for(int i=0;i<4;i++)field<float>(w[i],12)=out[i];
 return true;
}
inline bool rear(P fixed,P body,const Request& r){
 P wheels[4]{};float radius[4]{};
 if(!wheelSet(fixed,body,r,wheels,radius))return false;
 float rolling[2]{};
 for(int i=0;i<2;i++){
  P info=field<P>(fixed,0x2e8+8*i);
  rolling[i]=fabsf(field<float>(info,0xb94));
  if(!(rolling[i]<200))return false;
 }
 if(r.layout&&routeDrive(wheels,r.layout))driveFrames.fetch_add(1,std::memory_order_relaxed);
 {
  auto spin=[&](int i){return int(1.8f*(fabsf(field<float>(wheels[i],20))*radius[i]+fabsf(field<float>(wheels[i+1],20))*radius[i+1]));};
  frontSpin=spin(0);rearSpin=spin(2);
 }
 brakeOwner=r.box;brakeStamp=r.stamp;
 if(r.tuneTires()||r.visual){
  for(int i=0;i<4;i++)wheelInfo[i]=field<P>(fixed,0x2e8+8*i);
  rearOwner=r.box;seen=r.stamp;
 }
 if(r.recovery>0&&!r.lock){
  for(int i=0;i<4;i++){
   float& d=field<float>(wheels[i],12);
   if(d*field<float>(wheels[i],20)>=0)d*=1+std::min(1.f,r.recovery);
  }
  recovered.fetch_add(1,std::memory_order_relaxed);
 }
 // Pedal braking has been suppressed upstream. Induce controlled braking
 // slip only on the two front wheels, relative to each local rolling speed.
 if(r.frontOnly&&!r.lock&&r.pressure>0&&r.pressure<=1){
  bool clipped=false;
  for(int i=0;i<2;i++){
   float cap=rolling[i]*(1.f-.32f*r.pressure)/radius[i];
   float& omega=field<float>(wheels[i],0x14);
   float& impulse=field<float>(wheels[i],12);
   float before=omega,prior=impulse;
   omega=std::clamp(omega,-cap,cap);
   impulse=std::clamp(impulse,-cap-omega,cap-omega);
   clipped|=before!=omega||prior!=impulse;
  }
  if(clipped)frontClips.fetch_add(1,std::memory_order_relaxed);
  frontFrames.fetch_add(1,std::memory_order_relaxed);
 }
 if(!r.lock)return false;
 for(int i=2;i<4;i++){
  float cap=r.speed*(100-r.lock)*.01f/radius[i];
  float& omega=field<float>(wheels[i],0x14);
  float& drive=field<float>(wheels[i],12);
  omega=std::clamp(omega,-cap,cap);
  drive=std::clamp(drive,-cap-omega,cap-omega);
 }
 return true;
}

inline bool knownWheel(P info){
 for(auto& wheel:wheelInfo)if(info==wheel.load())return true;
 return false;
}
inline bool tire(P info,P output,const Request& r,uint64_t now){
 if(!r.tuneTires()||!ptr(info)||!ptr(output)||r.box!=rearOwner||now-seen.load()>95||
    !knownWheel(info))return false;
 P w=field<P>(info,0x1188);
 if(!ptr(w))return false;
 float radius=field<float>(info,0x1290);
 float spin=field<float>(w,0x14)*radius;
 float road=field<float>(info,0xb94),side=field<float>(info,0xb90);
 if(!(radius>.05f&&radius<4&&fabsf(spin)<300&&fabsf(road)<150&&fabsf(side)<150))return false;
 float& longitudinal=field<float>(output,0x70);
 float& lateral=field<float>(output,0x74);
 if(!(longitudinal>0&&longitudinal<8&&lateral>0&&lateral<8))return false;
 contacts.fetch_add(1,std::memory_order_relaxed);
 auto slip=contactSlip(spin,road,side);
 bool back=info==wheelInfo[2]||info==wheelInfo[3];
 float scale=1.f-.01f*std::clamp(r.loss,0,90)*slip.amount;
 float drag=back?1.f-.01f*std::clamp(r.lockLoss,0,90)*slip.blocking:1.f;
 // Set the two per-step coefficients, preserving the game's separate terrain factor.
 float base=.01f*std::clamp(r.grip,40,gripMost);
 float targetLat=(r.grip<=gripMost?base:lateral)*scale;
 float targetLong=(r.grip<=gripMost?base:longitudinal)*scale*drag;
 lateral=targetLat;
 longitudinal=targetLong;
 if(info==wheelInfo[2]){
  rearSlip.store(unsigned(slip.amount*100+.5f),std::memory_order_relaxed);
  rearLong.store(unsigned(longitudinal*1000+.5f),std::memory_order_relaxed);
  rearLat.store(unsigned(lateral*1000+.5f),std::memory_order_relaxed);
 }
 return true;
}
}
