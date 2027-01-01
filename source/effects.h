#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
// Sound and marks of the tires, steering wheel. Nothing in here touches physics.
//
// Squeal: 0x559bed0 plays the five skid sounds of a wheel (MainSkid, SideSkid,
// WetSkid, DriveWheelSlip and one more). All of them share one linear volume.
// Cockpit: 0x548b890 poses the driver. It turns the steering input into a phase
// from 0 (left) to 1 (right) and hands phase and range in degrees to the arm
// animation. The range counts to each side. The same two values give the angle
// of the steering wheel, which 0x548bc48 stores for the bone. Replacing only that
// angle turns the wheel independently of the hands.
// 0x3d6c9d0 is a second writer. It sets the steering wheel bone and the front
// wheels (+0x12bc) to the plain steering input, for cars with a player as driver.
// Stock both agree. With countersteering they do not and the hands jump between.
// Marks: 0x105f360 adds a piece of tire mark. The width comes with its request,
// the opacity is the top byte of the color. 0x105fdb0 hands the piece to the
// trail with the given id. Twin tires use a second id, extra layers use more.
namespace effects {
using P=uintptr_t;
constexpr int squealRva=0x559bfc3;
constexpr int markRva=0x105f360,inkRva=0x105f9a1,layerRva=0x105fa5d,addMarkRva=0x105fdb0;
constexpr int poseRva=0x548badd,rangeRva=0x548bbe0,wheelRva=0x548bc48,inputBoneRva=0x3d6cac0,inputWheelRva=0x3d6cc2a,maxSteerRva=0x4fe3520;
// Written by the script thread, read by the hooks.
inline std::atomic<float> volume{1.f};
inline std::atomic<uint32_t> owner{0};
inline std::atomic<P> frontWheel[2]{};
inline std::atomic<uint64_t> heartbeat{0};
inline std::atomic<float> markWidth{1.f},markInk{1.f};
inline std::atomic<int> markLayers{1};
// bit 0 squeal, bits 1 and 2 unused (tire smoke until 0.18.40), bit 3 tire marks, bit 4 steering wheel
inline std::atomic<unsigned> ready{0},fault{0};
inline std::atomic<unsigned> squeals{0},marks{0};
// Steering wheel: range in degrees from lock to lock, 0 leaves everything stock.
inline std::atomic<float> wheelRange{0},wheelExtra{1.f},wheelSoft{.5f};
// Turn of a connected steering wheel, -1 to 1 with left positive.
inline std::atomic<float> ownTurn{0};
inline std::atomic<uint64_t> ownTime{0};
// Angle of the steering wheel bone in radians, shared with the second writer.
inline std::atomic<float> boneShared{0};
inline std::atomic<uint64_t> boneTime{0};
// Front wheel angle from physics, kept before the second writer replaces it.
struct Kept {std::atomic<float> angle{0};std::atomic<uint64_t> time{0};};
inline Kept kept[2];
inline std::atomic<unsigned> inputWrites{0};
inline std::atomic<float> bonePeak{0},wheelGap{0};
inline std::atomic<bool> cockpit{false};
inline std::atomic<unsigned> poses{0};
inline std::atomic<float> stockRange{0},stockLock{0},wishAngle{0},roadAngle{0},shownPhase{.5f},wheelAngle{0},handAngle{0},wheelPeak{0};
// Opacity of the last mark before and after the change.
inline std::atomic<int> inkBefore{0},inkAfter{0};
template<class T> inline T read(P p,int o){return *reinterpret_cast<const T*>(p+o);}
inline bool mine(P vehicle){
 uint32_t id=owner.load(std::memory_order_relaxed);
 return id&&vehicle&&read<uint32_t>(vehicle,0x9c)==id;
}
// Half on the slider should sound about half as loud, so follow the ear.
inline float loudness(int percent){float v=std::clamp(percent,0,100)*.01f;return v*v;}
// One layer cannot get darker than full opacity, and the texture itself is
// translucent. Above 100% the strength is spread over up to four layers.
struct Marks {int layers=1;float ink=1;};
inline Marks marksFor(int percent){
 float s=std::clamp(percent,0,500)*.01f;
 int n=std::clamp(int(std::ceil(s)),1,4);
 return {n,s/float(n)};
}
inline uint32_t inked(uint32_t color,float ink){
 return (color&0xffffffu)|(uint32_t(std::min(255.f,float(color>>24)*ink+.5f))<<24);
}
// mark request: +0 wheel, +0x60 width, +0x70 vehicle
inline bool widen(P request){
 if(!mine(read<P>(request,0x70)))return false;
 *reinterpret_cast<float*>(request+0x60)*=markWidth.load(std::memory_order_relaxed);
 return true;
}
// trail piece: +0xb8 trail id, +0xd8 material, +0xfc color. The game tints both in place.
template<class Add> inline void layer(P piece,int layers,Add add){
 auto& id=*reinterpret_cast<uint64_t*>(piece+0xb8);
 auto& material=*reinterpret_cast<uint32_t*>(piece+0xd8);
 auto& color=*reinterpret_cast<uint32_t*>(piece+0xfc);
 const auto keepId=id;const auto keepMaterial=material,keepColor=color;
 for(int i=1;i<layers;++i){
  id=keepId+1+i;add(piece);
  material=keepMaterial;color=keepColor;
 }
 id=keepId;
}
// Share of the wheel range for a road wheel angle, -1 to 1. Around the center it
// has the ratio of the stock lock. Toward the added drift lock it gets slower,
// so the end of the range is the real end of the steering.
inline float wheelShare(float angle,float lock,float extra){
 if(!std::isfinite(angle)||!(lock>.05f&&lock<1.6f))return 0;
 extra=std::clamp(extra,1.f,2.f);
 float t=std::min(fabsf(angle)/lock,extra);
 return std::copysign(t/(1.f+t*(extra-1.f)/extra),angle);
}
// Critically damped follower with a speed limit. Never overshoots.
struct Follower {
 float value=0,speed=0;
 void step(float target,float time,float limit,float dt){
  const float omega=2.f/time,x=omega*dt,decay=1.f/(1.f+x+.48f*x*x+.235f*x*x*x);
  const float change=std::clamp(value-target,-limit*time,limit*time),goal=value-change;
  const float pull=(speed+omega*change)*dt;
  float next=goal+(change+pull)*decay;
  speed=(speed-omega*pull)*decay;
  if((target>value)==(next>target)){next=target;speed=0;}
  value=next;
 }
};
// Steering wheel in degrees and the lean of the arm animation. The game ties the
// hands to the steering wheel bone, so they turn with it over the whole range. The
// animation below only sways gently. Following the wheel inside its short stock range
// made the arms flap. With grip both share one angle.
struct WheelRig {
 P vehicle=0;double time=0;
 Follower wheel,hands;
 static float handGoal(float angle,float reach){return reach*std::tanh(angle/180.f);}
 void step(P owned,double now,float target,float reach,float soft,bool grip=false,bool own=false){
  const double passed=now-time;
  soft=std::clamp(soft,0.f,1.f);reach=std::max(reach,0.f);
  if(owned!=vehicle||!(passed>=0&&passed<.25)){
   wheel={target,0};hands={handGoal(target,reach),0};
  }else if(passed>0){
   const float dt=float(passed);
   // A connected wheel is read 250 times a second and needs no smoothing, that would only be delay.
   if(own)wheel.step(target,.006f,8000.f,dt);else wheel.step(target,.03f+.24f*soft,1500.f-1200.f*soft,dt);
   hands.step(handGoal(wheel.value,reach),.25f,150.f,dt);
  }
  if(grip)hands=wheel;
  vehicle=owned;time=now;
 }
};
// The game poses the driver on changing worker threads. All of them have to share
// one state. One state per thread made wheel and hands jump back to old angles.
struct SharedRig {
 WheelRig rig;
 std::atomic_flag busy=ATOMIC_FLAG_INIT;
 WheelRig step(P owned,double now,float target,float reach,float soft,bool grip,bool own=false){
  while(busy.test_and_set(std::memory_order_acquire)){}
  // A thread that waited may bring an older time. That is no reason to restart.
  if(owned!=rig.vehicle||now>=rig.time||rig.time-now>1)rig.step(owned,now,target,reach,soft,grip,own);
  const WheelRig shown=rig;
  busy.clear(std::memory_order_release);
  return shown;
 }
};
inline SharedRig sharedRig;
// Steadiness of the last seconds, for the log only: largest step per pose, how often
// the front wheels change direction by more than half a degree, and the threads.
struct Steady {
 std::atomic<float> wheel{0},road{0},lastWheel{0},lastRoad{0},lastStep{0};
 std::atomic<unsigned> turns{0},threads{0};
 std::atomic<uint32_t> ids[16]{};
 void add(float wheelDeg,float roadDeg,uint32_t thread){
  const float a=fabsf(wheelDeg-lastWheel.exchange(wheelDeg)),b=roadDeg-lastRoad.exchange(roadDeg);
  if(a>wheel)wheel=a;
  if(fabsf(b)>road)road=fabsf(b);
  if(fabsf(b)>.5f){if(b*lastStep.exchange(b)<0)turns++;}
  for(auto& id:ids){
   uint32_t none=0;
   if(id==thread)return;
   if(id.compare_exchange_strong(none,thread)){threads++;return;}
   if(none==thread)return;
  }
 }
 void reset(){wheel=road=0;turns=threads=0;for(auto& id:ids)id=0;}
};
inline Steady steady;
inline void peak(std::atomic<float>& store,float value){
 if(std::isfinite(value)&&value>store.load(std::memory_order_relaxed))store=value;
}
// Called before the second writer replaces the angle of a front wheel.
inline void keepAngle(P wheel,float input,uint64_t now){
 for(int i=0;i<2;i++)if(wheel&&wheel==frontWheel[i].load(std::memory_order_relaxed)){
  float real=read<float>(wheel,0x12bc);
  if(!std::isfinite(real)||fabsf(real)>=1.6f)return;
  auto& k=kept[i];
  // Equal to the input it may be what this writer left before. Keep the fresh one.
  if(fabsf(real-input)<.01f&&now-k.time.load(std::memory_order_relaxed)<40)return;
  peak(wheelGap,fabsf(real-input));
  k.angle=real;k.time=now;
 }
}
inline float wheelAngleOf(int i,P wheel,uint64_t now){
 auto& k=kept[i];
 return now-k.time.load(std::memory_order_relaxed)<100?k.angle.load(std::memory_order_relaxed):read<float>(wheel,0x12bc);
}
// Mean angle of the front wheels, which includes countersteering.
inline bool frontAngle(P vehicle,float& angle,uint64_t now=0){
 P a=frontWheel[0].load(std::memory_order_relaxed),b=frontWheel[1].load(std::memory_order_relaxed);
 if(!a||!b||read<P>(a,0x1160)!=vehicle||read<P>(b,0x1160)!=vehicle)return false;
 angle=now?.5f*(wheelAngleOf(0,a,now)+wheelAngleOf(1,b,now)):.5f*(read<float>(a,0x12bc)+read<float>(b,0x12bc));
 return std::isfinite(angle)&&fabsf(angle)<1.6f;
}
// Pose of the driver: +0x30 steering input, +0x34 phase, +0x64 and +0x68 its filter.
inline void setPhase(P pose,float phase){
 *reinterpret_cast<float*>(pose+0x34)=phase;
 *reinterpret_cast<float*>(pose+0x64)=phase;*reinterpret_cast<float*>(pose+0x68)=0;
}
// Bits of the layout check. The first person view
// (32) is optional and must never keep the others from starting.
constexpr unsigned neededHooks=25,lookHook=32;
constexpr bool startable(unsigned found){return (found&neededHooks)==neededHooks;}
int start(uintptr_t base);
void stop();
bool gone();
}
