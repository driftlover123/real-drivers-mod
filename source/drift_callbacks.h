#include "drift.h"
namespace drift {
std::atomic<P> shaftOwner{0};
std::atomic<uint64_t> shaftStamp{0};
std::atomic<int> shaftLayout{0};
void shaftFrame(SafetyHookContext& c){
 Request r;
 if((fault.load()&17)||!read(r,GetTickCount64())||!r.layout||r.box!=c.rdi||r.engine!=c.rbx||!ptr(c.rsi))return;
 __try{
  if(field<P>(c.rsi,16)!=c.r14)return;
  if(shaftSpeed(field<P>(c.rsi,8),c.r14,r,c.xmm0.f32[0],unsigned(c.rbp),c.xmm12.f32[0],c.xmm14.f32[0])){
   shaftOwner=r.box;shaftLayout=r.layout;shaftStamp=r.stamp;
   shaftFrames.fetch_add(1,std::memory_order_relaxed);
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(16);}
}
void driven(P fixed,P body,const Request* r){
 if(drivenBusy.test_and_set(std::memory_order_acquire))return;
 __try{
  P wheels[4]{};float radius[4]{};
  if(!r)drivenWheels.release();
  else if(wheelSet(fixed,body,*r,wheels,radius))drivenWheels.sync(fixed,wheels,*r);
  drivenOurs=drivenWheels.ours;drivenLayout=drivenWheels.layout;drivenBox=drivenWheels.box;
 }__finally{drivenBusy.clear(std::memory_order_release);}
}
// Runs for every car, so the marks also go when the driver has left the changed one. A single
// missed request is no reason, that would take the engine off for a step.
bool drivenDone(const Request* r,uint64_t now){
 if(!drivenOurs.load())return false;
 return r?r->box!=drivenBox||r->layout!=drivenLayout:int64_t(now-drivenSeen.load())>300; // another thread may be a little ahead
}
void weightFrame(SafetyHookContext& c){
 Request r;
 const uint64_t now=GetTickCount64();
 const bool wanted=!(fault.load()&17)&&read(r,now);
 if(wanted&&r.box==drivenBox)drivenSeen=now;
 if(drivenDone(wanted?&r:nullptr,now))driven(0,0,nullptr);
 if(!wanted)return;
 __try{
  if(!owner(c.rsi,r))return;
  if(routeWeights(c.rdi,c.rsi,r)){drivenSeen=now;weightFrames++;driven(c.rdi,c.rsi,&r);}
  else if(r.layout)weightRejects++;
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(16);}
}
void setupFrame(SafetyHookContext& c){
 Request r;
 if((fault.load()&17)||!read(r,GetTickCount64())||!r.layout)return;
 // Validate the two stack-local records at the call to the axle selector.
 if(c.rdx!=c.rsp+0xa0||c.rcx!=c.rsp+0x14e0||c.r12!=c.rdx||c.r15!=c.rcx)return;
 __try{
  if(!owner(c.rdx,r)||field<int>(c.rcx,0x64)!=4)return;
  if(routeGroups(c.rdx,r,true))setupFrames++;
  else setupRejects++;
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(16);}
}
void torqueFrame(SafetyHookContext& c){
 Request r;
 if((fault.load()&17)||!read(r,GetTickCount64())||!ptr(c.rsi)||c.rdi!=c.r13)return;
 __try{
  if(field<P>(c.rsi,16)!=c.rdi||!owner(c.rdi,r))return;
  P fixed=field<P>(c.rsi,8);
  if(!ptr(fixed)||field<int>(fixed,0x64)!=4)return;
  diffMask=(field<unsigned char>(c.rdi,0x10a2)?1:0)|
           (field<unsigned char>(c.rdi,0x10d6)?2:0)|
           (field<unsigned char>(c.rdi,0x110a)?4:0);
  static Driveline line;
  static std::atomic_flag using_=ATOMIC_FLAG_INIT;
  if(!using_.test_and_set(std::memory_order_acquire)){
   __try{if(!driveline(fixed,c.rdi,r,line,GetTickCount64()))lineRejects.fetch_add(1,std::memory_order_relaxed);}
   __finally{using_.clear(std::memory_order_release);}
  }
  if(!r.layout)return;
  if(routeGroups(c.rdi,r))groupFrames++;
  else groupRejects++;
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(16);}
}
void brakeFrame(SafetyHookContext& c){
 Request r;
 if((fault.load()&1)||!read(r,GetTickCount64())||!ptr(c.rsi))return;
 __try{
  if(r.layout&&((fault.load()&16)||shaftOwner!=r.box||shaftLayout!=r.layout||GetTickCount64()-shaftStamp.load()>95))r.layout=0;
  if(rear(field<P>(c.rsi,8),field<P>(c.rsi,16),r))brakes.fetch_add(1,std::memory_order_relaxed);
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(1);}
}
void sampleLock(P sim,P box){
 __try{
  P data=field<P>(sim,0x48);
  if(!ptr(data))return;
  float angle=roadDegrees(field<float>(data,8));
  if(angle>0){stockAngle.store(angle);lockOwner.store(box);}
 }__except(EXCEPTION_EXECUTE_HANDLER){}
}
void steerFrame(SafetyHookContext& c){
 Request r;
 WheelSteer wheel;const auto now=GetTickCount64();
 if((fault.load()&2)||!ptr(c.rcx))return;
 const bool physics=read(r,now),driven=readWheel(wheel,now);
 if(!physics&&!driven)return;
 if(driven){r.box=wheel.box;r.engine=wheel.engine;}
 __try{
  int mode=field<int>(c.rsp,0x28);
  if(mode!=1&&mode!=2)return;
  P sim=field<P>(c.rcx,0xc0);
  if(!ptr(sim)||!owner(sim+0x2e30,r)||field<int>(sim,0x74)!=4)return;
  if(lockOwner.load()!=r.box)sampleLock(sim,r.box);
  if(driven){
   // The steering channel of the car stays at zero for the wheel. xmm3 is then the
   // pure alignment that a released stick gets.
   const float game=std::isfinite(c.xmm3.f32[0])?c.xmm3.f32[0]:0.f;
   gameAlign=game;gameAlignStamp=now;
   c.xmm1.f32[0]=wheel.total(std::clamp(liveTurn.load()+liveLead.load(),-1.f,1.f),now-liveTurnAt.load()<=60);c.xmm3.f32[0]=0;
   wheelSteps.fetch_add(1,std::memory_order_relaxed);
   return;
  }
  if(!(r.blend>0))return;
  float& input=c.xmm1.f32[0];
  float before=input;
  if(!mixSteering(r,input,c.xmm3.f32[0]))return;
  assisted.fetch_add(1,std::memory_order_relaxed);
  if(input!=before)turns.fetch_add(1,std::memory_order_relaxed);
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(2);}
}
// Between the steering angle and its limits: xmm0 is the lower one, xmm2 the upper one.
void limitFrame(SafetyHookContext& c){
 if((fault.load()&64)||!ptr(c.rsi)||!ptr(c.rbx))return;
 Request r;WheelSteer wheel;const auto now=GetTickCount64();
 const bool physics=read(r,now),driven=readWheel(wheel,now);
 if(!physics&&!driven)return;
 if(driven){r.box=wheel.box;r.engine=wheel.engine;}
 __try{
  const P sim=field<P>(c.rsi,0xc0);
  if(!ptr(sim)||!owner(sim+0x2e30,r)||field<int>(sim,0x74)!=4)return;
  const float stop=c.xmm2.f32[0];
  if(c.xmm0.f32[0]!=-stop)return;
  const float wide=widerStop(stop,field<float>(c.rbx,0x1300));
  c.xmm2.f32[0]=wide;c.xmm0.f32[0]=-wide;
  limitFrames.fetch_add(1,std::memory_order_relaxed);
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(64);}
}
void tireFrame(SafetyHookContext& c){
 if((fault.load()&4)||!c.rdi||!knownWheel(c.rdi))return;
 Request r;auto now=GetTickCount64();
 if(!read(r,now))return;
 __try{
  if(tire(c.rdi,c.rsi,r,now))gripFrames.fetch_add(1,std::memory_order_relaxed);
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(4);}
}
// Model transform only. Leave wheel angle and shared model data untouched.
void visualFrame(SafetyHookContext& c){
 if((fault.load()&8)||!c.r14||(c.r14!=wheelInfo[0]&&c.r14!=wheelInfo[1]))return;
 Request r;auto now=GetTickCount64();
 if(!read(r,now,visualHold)||!visualAllowed(c.r14,r,now))return;
 __try{
  float a=field<float>(c.r14,0x12bc);
  float& scale=c.xmm0.f32[0];
  modelScale=scale;
  scale=displayScale(scale,a,r.visual);
  wheelDeg=a*57.29578f;visualDeg=a*scale*57.29578f;
  visualFrames.fetch_add(1,std::memory_order_relaxed);
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(8);}
}
// Right after the forces of tires, suspension and air, once per physics step. The torque
// goes through the function that the game uses for its own forces.
constexpr int yawRva=0x5133c5d,forceRva=0x5193bd0;
using AddForce=void(*)(void*,const float*,const float*,float);
AddForce addForce=nullptr;
void yawFrame(SafetyHookContext& c){
 static YawDamper damper;
 static std::atomic_flag using_=ATOMIC_FLAG_INIT;
 Request r;const auto now=GetTickCount64();
 if(fault.load()&32)return;
 // The tires also count for a wheel without drift physics, the brake does not.
 WheelSteer wheel;
 const bool driven=readWheel(wheel,now),yaw=read(r,now)&&addForce&&(r.yawBrake>0||r.yawLimit>0||r.yawInertia>0||r.straight>0||r.rearHold>0);
 if(!driven&&!yaw)return;
 if(!ptr(c.rsi)||c.r15!=c.rsi+0x10||c.rbx!=c.rsi+0x2e30||!ptr(c.rdi))return;
 if(using_.test_and_set(std::memory_order_acquire))return;
 __try{
  if(driven){
   Request own;own.box=wheel.box;own.engine=wheel.engine;
   if(owner(c.rbx,own)&&field<P>(c.rdi,8)==c.r15&&field<P>(c.rdi,16)==c.rbx){
    const float dt=field<float>(c.r15,0x48);
    if(dt>.0005f&&dt<.05f&&sampleTires(c.r15,c.rbx,dt)){rackAt=now;rackSteps.fetch_add(1,std::memory_order_relaxed);}
    else rackRejects.fetch_add(1,std::memory_order_relaxed);
   }
  }
  if(yaw&&owner(c.rbx,r)&&field<P>(c.rdi,8)==c.r15&&field<P>(c.rdi,16)==c.rbx){
   const float dt=field<float>(c.r15,0x48),mass=field<float>(c.r15,0x7c),turning=field<float>(c.r15,0xa8),inverse=field<float>(c.r15,0xb8);
   const float* v=&field<float>(c.rbx,0x200);const float* spin=&field<float>(c.rbx,0x210);const float* up=&field<float>(c.rbx,0x240);
   const float size=up[0]*up[0]+up[1]*up[1]+up[2]*up[2];
   if(mass>200&&mass<40000&&turning>50&&turning<400000&&fabsf(turning*inverse-1)<.05f&&size>.98f&&size<1.02f&&dt>.0005f&&dt<.05f){
    const float rate=spin[0]*up[0]+spin[1]*up[1]+spin[2]*up[2];
    float change=damper.step(r.box,now,dt,rate,v,up,r.yawBrake,r.yawLimit,r.yawInertia,r.straight,r.yawWanted);
    // Force to the left behind the center turns the car to the right. The distance of the
    // axle is close to the radius of gyration.
    if(r.rearHold>0)change-=rearHold(c.r15,c.rbx,mass,r.rearHold)*sqrtf(turning/mass)/turning*dt;
    else rearAdded=0;
    yawRate=rate;yawExcess=damper.excess;yawMass=mass;yawInertiaZ=turning;
    if(change!=0&&std::isfinite(change)){
     const float t=change*turning/dt;
     alignas(16) float force[4]={},torque[4]={up[0]*t,up[1]*t,up[2]*t,0};
     addForce(reinterpret_cast<void*>(c.rdi),force,torque,dt);
     yawTaken=yawTaken.load()+change;
     // Share of the change that the car really made, should be 1.
     if(fabsf(change)>.002f)yawEffect=(spin[0]*up[0]+spin[1]*up[1]+spin[2]*up[2]-rate)/change;
    }
    yawSteps.fetch_add(1,std::memory_order_relaxed);
   }else yawRejects.fetch_add(1,std::memory_order_relaxed);
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(32);}
 using_.clear(std::memory_order_release);
}
unsigned layout(P base){
 __try{
  unsigned flags=0;
  if(!memcmp((void*)(base+0x519118c),"\x4b\x8b\xbc\xfc\x70\x12\x00\x00",8)&&
     !memcmp((void*)(base+0x51911f8),"\xc5\xf8\x28\x74\x24\x20\xc5\xf8\x28\x7c\x24\x30",12))flags|=1;
  if(!memcmp((void*)(base+0x5135ca0),"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53",12))flags|=2;
  if(!memcmp((void*)(base+0x5136053),"\xc4\xc1\x7a\x10\x44\x24\x08\xc5\xfa\x58\xd0",11)&&
     !memcmp((void*)(base+limitRva),"\xc5\xf8\x2e\xc1\x0f\x96\xc0\xc5\xf8\x2e\xca\x0f\x96\xc1",14))flags|=64;
  if(!memcmp((void*)(base+0x51d5f48),"\x48\x8b\x87\x90\x11\x00\x00\xa8\x04\x0f\x85\x8d\x03\x00\x00",15)&&
     !memcmp((void*)(base+0x51d5f21),"\xc5\xfa\x11\x86\x90\x00\x00\x00",8))flags|=4;
  if(!memcmp((void*)(base+0x4e2b1bf),"\xc5\xfa\x10\x80\x18\x02\x00\x00\xc4\xc1\x7a\x59\x86\xbc\x12\x00\x00\xc4\xe2\x79\x18\xd8",22))flags|=8;
  if(!memcmp((void*)(base+0x5191d6d),"\xc5\xfa\x59\x4a\x08\xc5\xfa\x11\x4a\x08\x48\x39\xc8\x75\xe6\x45\x85\xc9\x0f\x8e\xf8\x01\x00\x00",24)&&
     !memcmp((void*)(base+0x5191d85),"\xc5\xfa\x10\x35\x4b\x51\xe3\x00",8)&&
     !memcmp((void*)(base+0x51909a1),"\x4c\x89\xa4\x24\x88\x00\x00\x00\xe8\xc2\x05\x00\x00",13)&&
     !memcmp((void*)(base+0x519ba20),"\xc5\xfa\x10\x15\xb0\xb4\xe2\x00\xc4\xe2\x79\x18\x1d\x17\xb5\xe2\x00",17)&&
     !memcmp((void*)(base+0x519beee),"\x0f\x85\x2c\xfb\xff\xff",6)&&
     !memcmp((void*)(base+0x5198ab9),"\xc5\x7a\x59\x64\x24\x7c\x48\x8b\x46\x08\xc5\xf8\x28\xf8\x80\x78\x71\x00",18)&&
     !memcmp((void*)(base+0x5198b80),"\xe8\x6b\x0d\x00\x00",5)&&
     !memcmp((void*)(base+0x519c2ca),"\xc4\xc1\x7a\x58\x47\x14",6))flags|=16;
  if(!memcmp((void*)(base+0x5133c55),"\x48\x89\xf9\xe8\x43\xbb\x13\xfb\x8b\x46\x6c\x4c\x89\xf9\x48\x89\xfa\xff\xc8\x39\x86\x54\x43\x00\x00",25)&&
     !memcmp((void*)(base+forceRva),"\x48\x83\xec\x48\xc4\xe2\x79\x18\xc3\xc5\xf8\x59\x0a\x48\x8d\x54\x24\x30\xc5\xf8\x29\x4c\x24\x30\xc4\xc1\x78\x59\x00",29)&&
     !memcmp((void*)(base+0x26fcee),"\xc5\xf8\x28\xb0\xa0\x00\x00\x00",8))flags|=32;
  return flags;
 }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
}
