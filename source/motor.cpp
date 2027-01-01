// Vehicle sound snapshot locations from Kerosene drivetrain/vehicle_audio.cpp
// (MIT). Only affect the driver's own engine while the driveline is open.
#define NOMINMAX
#include <windows.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include "audio/safetyhook.hpp"
#include "drift_callbacks.h"
#include "camera_bridge.h"
#include "gear_up.h"
#include "effects.h"
#include "driver_look.h"
#include "game_rumble.h"
// Installing or removing a hook rewrites code that eight game threads may be running.
// A thread that pauses inside those few bytes continues in the middle of the new
// jump. So the hooks go in once after loading and stay until the mod is unloaded.
// Without fresh orders from the script every callback leaves the game alone.
namespace hooks {
constexpr uint64_t lost=600000; // only if the unload handler never came
inline bool stay(const std::atomic<bool>& quit,const std::atomic<uint64_t>& alive){
 return !quit.load()&&GetTickCount64()-alive.load()<lost;
}
// First back to the original code, then time for every thread to leave our code,
// and only then the memory is freed by the destructors.
template<class... H> void retire(H&... h){
 auto off=[](SafetyHookMid& m){if(m){auto r=m.disable();(void)r;}};
 (off(h),...);
 Sleep(150);
}
}
namespace motor {
using U=uint64_t;
std::atomic<U> voice{0},heartbeat{0};
std::atomic<int> state{0};
std::atomic<U> retryAt{0},alive{0};
std::atomic<bool> leaving{false};
std::atomic<unsigned> events{0};
uintptr_t image=0;
U sample(SafetyHookContext& c){
 U s=voice.load(std::memory_order_relaxed);
 if(!s||uint32_t(s>>32)!=uint32_t(c.rbp)||GetTickCount64()-heartbeat.load()>200)return 0;
 return s;
}
void throttle(SafetyHookContext& c){
 if(auto s=sample(c))c.xmm0.f32[0]=float((s>>16)&65535)/65535.f;
}
void pitch(SafetyHookContext& c){
 if(auto s=sample(c)){c.xmm1.f32[0]=float(s&65535)/65535.f;events.fetch_add(1,std::memory_order_relaxed);}
}
bool compatible(uintptr_t base){
 __try{
  return base&&!memcmp((void*)(base+0x83e8ff),"\x8b\xa8\x9c\x00\x00\x00",6)
   &&!memcmp((void*)(base+0x83ea0b),"\xc5\xfa\x10\x44\x11\x34\x48\x8d\x04\x11",10)
   &&!memcmp((void*)(base+0x83ea43),"\xc5\xf0\x55\xca\xc5\xfa\x11\x0e\xc5\xfa\x10\x4c\x11\x78\xc5\xfa\x11\x4e\x04",19)
   &&!memcmp((void*)(base+0x83e959),"\xe8\x02\x44\x68\x04\x48\x89\xd9\xc5\xfa\x11\x46\x08",13)
   &&!memcmp((void*)(base+0x83e966),"\xe8\xf5\x43\x68\x04\x48\x89\xd9\xc5\xfa\x11\x46\x0c",13);
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool cameraLayout(uintptr_t base){
 __try{
  return !memcmp((void*)(base+bridge::updateRva),"\x56\x57\x53\x48\x81\xec\x20\x01\x00\x00",10)
   &&!memcmp((void*)(base+0x15add03),"\xc5\xf8\x28\x86\xf0\x02\x00\x00",8)
   &&!memcmp((void*)(base+0x3eb1ef0),"\x8b\x05\x4e\xd0\xd0\x06\xc3",7)
   &&!memcmp((void*)(base+0x738420),"\xc5\xfa\x10\x05\x24\x6b\x48\x0a\xc3",9);
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void cameraFrame(SafetyHookContext& c){
 bridge::frame(c.rcx,*reinterpret_cast<volatile unsigned*>(image+bridge::frameRva),
  *reinterpret_cast<volatile float*>(image+bridge::stepRva));
}
bool gearLayout(uintptr_t base){
 __try{return gearUp::layout(base);}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void gearEnter(SafetyHookContext& c){
 __try{
  gearUp::enter(c.rcx,GetTickCount64(),drift::field<float>(c.rsp,0x28),drift::field<float>(c.rsp,0x38),drift::field<float>(c.rsp,0x40));
 }__except(EXCEPTION_EXECUTE_HANDLER){gearUp::clear();}
}
void gearLeave(SafetyHookContext& c){
 __try{gearUp::leave(c.rsi);}__except(EXCEPTION_EXECUTE_HANDLER){gearUp::clear();}
}
bool listen(){
 if(!compatible(image))return false;
 auto a=safetyhook::create_mid(image+0x83e95e,throttle);
 auto b=safetyhook::create_mid(image+0x83e96b,throttle);
 auto r=safetyhook::create_mid(image+0x83ea47,pitch);
 if(!a||!b||!r)return false;
 unsigned flags=drift::layout(image);
 SafetyHookMid rear,steer,tire,visual,view,shaft,torque,setup,weights,yaw,limit;
 // Destroyed in reverse order: no new entry while the exit hook still works.
 SafetyHookMid gearOut,gearIn;
 if(gearLayout(image)){
  gearOut=safetyhook::create_mid(image+gearUp::exitRva,gearLeave);
  if(gearOut)gearIn=safetyhook::create_mid(image+gearUp::entryRva,gearEnter);
 }
 gearUp::ready=bool(gearIn);
 if(cameraLayout(image))view=safetyhook::create_mid(image+bridge::updateRva,cameraFrame);
 bridge::ready=bool(view);
 if(flags&1)rear=safetyhook::create_mid(image+0x51911f8,drift::brakeFrame);
 if(flags&2)steer=safetyhook::create_mid(image+0x5135ca0,drift::steerFrame);
 if(steer&&(flags&64))limit=safetyhook::create_mid(image+drift::limitRva,drift::limitFrame);
 if(rear&&(flags&4))tire=safetyhook::create_mid(image+0x51d5f48,drift::tireFrame);
 if(rear&&(flags&8))visual=safetyhook::create_mid(image+0x4e2b1c7,drift::visualFrame);
 if(rear&&(flags&16))setup=safetyhook::create_mid(image+0x51909a1,drift::setupFrame);
 if(setup)weights=safetyhook::create_mid(image+0x5191d85,drift::weightFrame);
 if(weights)torque=safetyhook::create_mid(image+0x519ba20,drift::torqueFrame);
 if(torque)shaft=safetyhook::create_mid(image+0x5198abf,drift::shaftFrame);
 if(flags&32){
  drift::addForce=reinterpret_cast<drift::AddForce>(image+drift::forceRva);
  yaw=safetyhook::create_mid(image+drift::yawRva,drift::yawFrame);
 }
 drift::ready=(limit?64u:0u)|(yaw?32u:0u)|(shaft?16u:0u)|(rear?1u:0u)|(steer?2u:0u)|(tire?4u:0u)|(visual?8u:0u);
 state=2;
 while(hooks::stay(leaving,alive))Sleep(25);
 drift::ready=0;voice=0;bridge::ready=false;gearUp::ready=false;gearUp::clear();
 // The entry hook of the gearbox goes before its exit hook.
 hooks::retire(gearIn,limit,yaw,shaft,torque,weights,setup,view,visual,tire,steer,rear,gearOut,r,b,a);
 drift::driven(0,0,nullptr);
 return true;
}
DWORD WINAPI worker(void* module){
 bool ok=false;
 try{ok=listen();}catch(...){}
 if(!ok)retryAt=GetTickCount64()+2500;
 state=ok?0:-1;
 FreeLibraryAndExitThread(static_cast<HMODULE>(module),0);
}
void stop(){voice=0;heartbeat=0;}
void quit(){stop();leaving=true;}
bool gone(){return state.load()<=0;}
int start(uintptr_t base){
 if(leaving.load())return state.load();
 alive=GetTickCount64();
 // Insert can start the next copy while the previous callbacks are
 // still being removed. Recheck the original layout before every retry.
 if(state==0||(state<0&&GetTickCount64()>=retryAt.load())){
  retryAt=GetTickCount64()+2500;
  HMODULE self=nullptr;
  if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&worker),&self)){state=-1;return -1;}
  image=base;state=1;
  HANDLE thread=CreateThread(nullptr,0,worker,self,0,nullptr);
  if(thread)CloseHandle(thread);
  else{state=-1;FreeLibrary(self);}
 }
 return state.load();
}
int publish(uintptr_t base,U packed){
 voice=packed;heartbeat=GetTickCount64();
 return start(base);
}
unsigned samples(){return events.load();}
}
// Tire sound and marks run without drift physics, so they have their own hooks.
namespace effects {
std::atomic<int> state{0};
std::atomic<uint64_t> retryAt{0};
std::atomic<bool> leaving{false};
P image=0;
unsigned layout(P base){
 __try{
  unsigned flags=0;
  if(!memcmp((void*)(base+0x559bfb7),"\xc5\xfa\x10\x48\x10\x48\x8b\x86\x40\x0a\x00\x00\xc5\x72\x59\x9e\xbc\x0a\x00\x00\x48\x85\xc0",23))flags|=1;
  if(!memcmp((void*)(base+markRva),"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x81\xec\x48\x03\x00\x00",19)&&
     !memcmp((void*)(base+inkRva),"\xc5\x7a\x11\xac\x24\xc8\x01\x00\x00\x89\x84\x24\xcc\x01\x00\x00",16)&&
     !memcmp((void*)(base+layerRva),"\x48\x89\xf1\xc5\xf8\x77\xe8\x48\x03\x00\x00",11)&&
     !memcmp((void*)(base+addMarkRva),"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x81\xec\xa8\x02\x00\x00",19))flags|=8;
  if(!memcmp((void*)(base+poseRva),"\x48\x8b\x46\x08\x80\x78\x11\x01\x0f\x84\x55\x03\x00\x00",14)&&
     !memcmp((void*)(base+rangeRva-5),"\xe8\x30\x29\x73\xfb\x4c\x8d\x44\x24\x34\xba\xc3\xb9\xd4\x39",15)&&
     !memcmp((void*)(base+wheelRva),"\xc5\xfa\x11\xb0\x6c\x04\x00\x00",8)&&
     !memcmp((void*)(base+inputBoneRva-8),"\xc5\xfa\x59\x98\x18\x02\x00\x00\xb0\x01\x48\xc7\x44\x24\x28\x00\x00\x00\x00",19)&&
     !memcmp((void*)(base+inputWheelRva),"\xc5\xf8\x28\xce\xe8\x4d\x97\x3c\x01",9)&&
     !memcmp((void*)(base+maxSteerRva),"\x56\x53\x48\x83\xec\x28\x89\xd3\xe8\xc3\x02\x00\x00",13))flags|=16;
  if(!memcmp((void*)(base+driverLook::startRva),"\x56\x53\x48\x81\xec\x98\x00\x00\x00",9)&&
     !memcmp((void*)(base+driverLook::hookRva),"\xc5\xfa\x11\x46\x70\xc7\x46\x74\xcd\xcc\x4c\x3d\xb0\x01",14)&&
     !memcmp((void*)(base+0x3eb1ef0),"\x8b\x05\x4e\xd0\xd0\x06\xc3",7)&&
     !memcmp((void*)(base+0x738420),"\xc5\xfa\x10\x05\x24\x6b\x48\x0a\xc3",9))flags|=32;
  if(rumble::layout(base))flags|=64;
  return flags;
 }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
// Vibration for the steering wheel. Both hooks sit in one call of 0xc15e10.
void rumbleGate(SafetyHookContext& c){
 if(fault.load()&64)return;
 __try{c.rsi=rumble::gate(image,uint32_t(c.rsi),GetTickCount64());}
 __except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(64);}
}
void rumbleTake(SafetyHookContext& c){
 if(fault.load()&64)return;
 __try{rumble::take(image,c.rsi,GetTickCount64());}
 __except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(64);}
}
void rumblePop(SafetyHookContext& c){c.xmm1.f32[0]=rumble::pop(c.xmm1.f32[0],GetTickCount64());}
void rumbleSetting(){__try{rumble::full(image,false);}__except(EXCEPTION_EXECUTE_HANDLER){}}
void lookFrame(SafetyHookContext& c){
 if(fault.load()&32)return;
 __try{
  c.xmm0.f32[0]=driverLook::frame(c.rsi,*reinterpret_cast<volatile unsigned*>(image+driverLook::frameRva),
   *reinterpret_cast<volatile float*>(image+driverLook::stepRva),GetTickCount64(),c.xmm0.f32[0]);
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(32);}
}
void squealFrame(SafetyHookContext& c){
 c.xmm1.f32[0]*=volume.load(std::memory_order_relaxed);
 squeals.fetch_add(1,std::memory_order_relaxed);
}
// Wheels may run on several threads. All three hooks sit in one call of 0x105f360.
thread_local bool ownMark=false;
void markFrame(SafetyHookContext& c){
 ownMark=false;
 if(fault.load()&8)return;
 __try{ownMark=widen(c.rcx);}
 __except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(8);}
}
void inkFrame(SafetyHookContext& c){
 if(!ownMark)return;
 auto before=uint32_t(c.rax),after=inked(before,markInk.load(std::memory_order_relaxed));
 c.rax=after;inkBefore=int(before>>24);inkAfter=int(after>>24);
 marks.fetch_add(1,std::memory_order_relaxed);
}
void layerFrame(SafetyHookContext& c){
 if(!ownMark||(fault.load()&8))return;
 __try{layer(c.rsi,markLayers.load(std::memory_order_relaxed),reinterpret_cast<void(*)(P)>(image+addMarkRva));}
 __except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(8);}
}
// Set by poseFrame for the two hooks after it, all sit in one call of 0x548b890.
thread_local P posed=0;
thread_local bool turned=false;
thread_local float boneAngle=0;
void poseFrame(SafetyHookContext& c){
 posed=0;turned=false;
 const float range=wheelRange.load(std::memory_order_relaxed);
 if((fault.load()&16)||range<=0)return;
 __try{
  if(!mine(c.rdi))return;
  posed=c.rdi;
  float angle=0;
  if(!frontAngle(c.rdi,angle,GetTickCount64()))return;
  float lock=reinterpret_cast<float(*)(uint32_t,uint8_t)>(image+maxSteerRva)(read<uint32_t>(c.rdi,0x9c),read<uint8_t>(c.rdi,0xfa));
  double now=std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  // The range of the game counts to each side, the menu from lock to lock.
  float side=stockRange.load(std::memory_order_relaxed);
  if(!(side>=30&&side<=1080))side=135;
  // Other views keep the stock range.
  const bool inside=cockpit.load(std::memory_order_relaxed);
  const float half=inside?range*.5f:side;
  // A connected steering wheel is shown as it stands, from its newest reading.
  const auto shown=ownTime.load(std::memory_order_relaxed),tick=uint64_t(GetTickCount64());
  const bool own=shown&&tick<shown+200;
  const bool fresh=own&&tick<drift::liveTurnAt.load(std::memory_order_relaxed)+60;
  const float share=own?(fresh?drift::liveTurn:ownTurn).load(std::memory_order_relaxed):wheelShare(angle,lock,wheelExtra.load(std::memory_order_relaxed));
  const WheelRig rig=sharedRig.step(c.rdi,now,half*share,side*0.375f,wheelSoft.load(std::memory_order_relaxed),!inside,own);
  // Hands stay inside the range their animation was made for.
  float phase=.5f-.5f*std::clamp(rig.hands.value/side,-1.f,1.f);
  boneAngle=-rig.wheel.value*.01745329f;turned=true;
  boneShared=boneAngle;boneTime=GetTickCount64();
  wishAngle=read<float>(c.rsi,0x30);roadAngle=angle;stockLock=lock;shownPhase=phase;
  wheelAngle=rig.wheel.value;handAngle=rig.hands.value;
  wheelPeak=std::max(wheelPeak.load(),std::fabs(rig.wheel.speed));
  steady.add(rig.wheel.value,angle*57.29578f,GetCurrentThreadId());
  setPhase(c.rsi,phase);c.xmm8.f32[0]=phase;
  poses.fetch_add(1,std::memory_order_relaxed);
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(16);}
}
void rangeFrame(SafetyHookContext& c){
 if(posed&&posed==c.rdi){
  stockRange=c.xmm0.f32[0];
 }
}
void wheelFrame(SafetyHookContext& c){
 if(turned&&posed==c.rdi&&!(fault.load()&16))c.xmm6.f32[0]=boneAngle;
 turned=false;
}
// Second writer, gives the steering wheel bone the same angle as the pose.
void inputBoneFrame(SafetyHookContext& c){
 if((fault.load()&16)||wheelRange.load(std::memory_order_relaxed)<=0||uint32_t(c.r8)!=4)return;
 __try{
  if(!mine(c.rsi)||GetTickCount64()-boneTime.load(std::memory_order_relaxed)>=250)return;
  const float angle=boneShared.load(std::memory_order_relaxed);
  peak(bonePeak,fabsf(angle-c.xmm3.f32[0]));
  c.xmm3.f32[0]=angle;inputWrites.fetch_add(1,std::memory_order_relaxed);
 }__except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(16);}
}
void inputWheelFrame(SafetyHookContext& c){
 if(fault.load()&16)return;
 __try{keepAngle(c.rcx,c.xmm6.f32[0],GetTickCount64());}
 __except(EXCEPTION_EXECUTE_HANDLER){fault.fetch_or(16);}
}
bool listen(){
 // Any of them missing means that a previous copy is still being removed.
 const unsigned found=layout(image);
 if(!startable(found))return false;
 SafetyHookMid squeal,ink,layers,mark,pose,range,wheel,inputBone,inputWheel,look,shakeGate,shakeTake,shakePop;
 squeal=safetyhook::create_mid(image+squealRva,squealFrame);
 ink=safetyhook::create_mid(image+inkRva,inkFrame);
 layers=safetyhook::create_mid(image+layerRva,layerFrame);
 if(ink&&layers)mark=safetyhook::create_mid(image+markRva,markFrame);
 range=safetyhook::create_mid(image+rangeRva,rangeFrame);
 if(range)wheel=safetyhook::create_mid(image+wheelRva,wheelFrame);
 if(wheel)inputBone=safetyhook::create_mid(image+inputBoneRva,inputBoneFrame);
 if(inputBone)inputWheel=safetyhook::create_mid(image+inputWheelRva,inputWheelFrame);
 if(inputWheel)pose=safetyhook::create_mid(image+poseRva,poseFrame);
 if(found&lookHook)look=safetyhook::create_mid(image+driverLook::hookRva,lookFrame);
 if(found&64)shakeTake=safetyhook::create_mid(image+rumble::readRva,rumbleTake);
 if(shakeTake)shakePop=safetyhook::create_mid(image+rumble::popRva,rumblePop);
 if(shakePop)shakeGate=safetyhook::create_mid(image+rumble::gateRva,rumbleGate);
 ready=(squeal?1u:0u)|(mark?8u:0u)|(pose?16u:0u)|(look?32u:0u)|(shakeGate?64u:0u);
 state=2;
 while(hooks::stay(leaving,heartbeat))Sleep(25);
 ready=0;
 const bool shaken=bool(shakeGate);
 hooks::retire(shakeGate,shakePop,shakeTake,look,pose,inputWheel,inputBone,wheel,range,mark,layers,ink,squeal);
 // The vibration setting of the game counts again.
 if(shaken)rumbleSetting();
 return true;
}
DWORD WINAPI worker(void* module){
 bool ok=false;
 try{ok=listen();}catch(...){}
 if(!ok)retryAt=GetTickCount64()+2500;
 state=ok?0:-1;
 FreeLibraryAndExitThread(static_cast<HMODULE>(module),0);
}
void stop(){leaving=true;}
bool gone(){return state.load()<=0;}
int start(P base){
 if(leaving.load())return state.load();
 heartbeat=GetTickCount64();
 if(state==0||(state<0&&GetTickCount64()>=retryAt.load())){
  retryAt=GetTickCount64()+2500;
  HMODULE self=nullptr;
  if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&worker),&self)){state=-1;return -1;}
  image=base;state=1;
  HANDLE thread=CreateThread(nullptr,0,worker,self,0,nullptr);
  if(thread)CloseHandle(thread);
  else{state=-1;FreeLibrary(self);}
 }
 return state.load();
}
}
