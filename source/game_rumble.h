#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
// The game collects all controller vibration once per frame (0xc15e10): every running effect
// raises two motor values from 0 to 1 in the object of the active controller. Read there, the
// values are complete. While the steering wheel drives they
// move to its motor and the controller stays quiet.
namespace rumble {
using P=uintptr_t;
constexpr P gateRva=0xc15e34,readRva=0xc15f07;            // hooks
constexpr P devicesRva=0x9ab14c8;                         // 32 input devices of the game
constexpr P padTable=0x65f1cc0,playerTable=0x65f1c40;     // function tables of a controller
constexpr P settingRva=0xab7b158,allowedRva=0xab7b15c,scaleRva=0x6848190; // vibration setting 0 to 10, on, (setting/10)^2
constexpr P popRva=0xec3ceb;                               // an exhaust pop of the own car asks for 0.2 over 35 ms
constexpr uint64_t popMs=40;                              // length on the wheel
constexpr int strongAt=0x494,lightAt=0x490;               // slow heavy motor, fast light motor
inline std::atomic<float> strong{0},light{0};
inline std::atomic<uint64_t> stamp{0},wanted{0};          // last values, last order of the script
inline std::atomic<unsigned> frames{0},lent{0},seen{0};   // for the log
inline std::atomic<uint64_t> popAt{0};                    // last exhaust pop
inline std::atomic<unsigned> pops{0};
inline std::atomic<float> top{0};                         // strongest vibration since the last log line
inline float part(float v){return std::isfinite(v)?std::clamp(v,0.f,1.f):0.f;}
inline bool fresh(uint64_t at,uint64_t now,uint64_t span){return at&&now-at<=span;}
inline bool layout(P base){
 return !memcmp((void*)(base+gateRva-6),"\x8b\x35\xe0\x52\xf6\x09\x89\xf1\xe8\x85\xd8\x69\x04\x84\xc0\x0f\x84\xd0\x00\x00\x00\x89\xf0\x25",24)&&
  !memcmp((void*)(base+readRva-16),"\xc5\xfa\x10\x0d\x2d\x1c\xf6\x09\x48\x89\xc1\xe8\x49\x2f\x92\xff\xe8\x64\x01\x00\x00\xc6\x05\x15\x1c\xf6\x09\x00",28)&&
  !memcmp((void*)(base+0x5c90861),"\x44\x8b\x87\x30\x02\x00\x00\x45\x85\xc0\x45\x89\x86\x88\x38\x00\x00\x41\x0f\x95\x86\x8c\x38\x00\x00",25)&&
  !memcmp((void*)(base+popRva-8),"\xc5\xfa\x10\x0d\xa1\x62\x29\x05\xb9\x23\x00\x00\x00\x45\x31\xc0\xe8\x28\x9c\x26\x00",21)&&
  !memcmp((void*)(base+0x112d924),"\xc5\xf2\x59\x05\x64\xa8\x71\x05",8)&&
  !memcmp((void*)(base+0x439ee70),"\xc5\xf2\x5f\x81\x94\x04\x00\x00",8)&&
  !memcmp((void*)(base+0x439ee90),"\xc5\xf2\x5f\x81\x90\x04\x00\x00",8);
}
inline bool isPad(P base,P device){
 if(!device)return false;
 const P table=*reinterpret_cast<P*>(device);
 return table==base+padTable||table==base+playerTable;
}
// The game scales every effect with its vibration setting when the effect starts, and starts
// none at 0. That setting is for the controller: while the wheel drives, effects start at
// full strength. Afterwards the values follow from the setting again, like in the game.
inline void full(P base,bool on){
 const int n=*reinterpret_cast<volatile int*>(base+settingRva);
 if(n<0||n>10)return;
 const float scale=on?1.f:n?(n*.1f)*(n*.1f):1e-5f;
 const uint8_t allowed=on||n;
 auto s=reinterpret_cast<volatile float*>(base+scaleRva);auto a=reinterpret_cast<volatile uint8_t*>(base+allowedRva);
 if(*s!=scale)*s=scale;
 if(*a!=allowed)*a=allowed;
}
// Sound Vibration in the menu, 50 to 200. The lowest value adds nothing, but a loud sound still feels
// like a rough road, as the game mixes both. So the menu shows 50% there and not 0%.
inline float soundGain(int percent){return percent<=100?std::max(0,percent-50)/50.f:percent*.01f;}
// Exhaust pops have their own setting. So the wheel plays them apart from the road, and the
// game gets an empty effect.
inline float pop(float amount,uint64_t now){
 if(!fresh(wanted.load(std::memory_order_relaxed),now,150))return amount;
 popAt=now;pops.fetch_add(1,std::memory_order_relaxed);return 0;
}
// Nearly all vibration while driving comes from the sound of the game (0xb16eb0): one stream
// that holds road, hits and exhaust together. A curb or a hit also moves the car, a bang of
// the exhaust does not. Jolt looks for that movement: 1 is a hit, 0 a smooth ride.
struct Jolt {
 float last[3]={},calm[3]={},level=0,rough=0,change=0;int seen=0;
 // vel: speed of the car in m/s. load, usual: front axle in newton, 0 if unknown.
 float loadCalm=0;
 float step(float dt,const float* vel,float load,float usual){
  if(!(dt>.001f&&dt<.1f)||!std::isfinite(vel[0]+vel[1]+vel[2]+load+usual)){*this={};return 0;}
  level*=std::exp(-dt/.25f);
  rough=change=0;
  const float share=-std::expm1(-dt/.08f);
  for(int i=0;i<3;++i){
   const float now=(vel[i]-last[i])/dt;last[i]=vel[i];
   if(seen<1)continue;
   if(seen<2)calm[i]=now;
   change+=(now-calm[i])*(now-calm[i]);calm[i]+=(now-calm[i])*share;
  }
  change=std::sqrt(change);
  if(usual>0){
   if(!(loadCalm>0))loadCalm=load;
   rough=std::fabs(load-loadCalm)/usual;loadCalm+=(load-loadCalm)*share;
  }else loadCalm=0;
  if(seen<3){++seen;return level;}
  auto rise=[](float a,float b,float v){v=std::clamp((v-a)/(b-a),0.f,1.f);return v*v*(3-2*v);};
  level=std::max({level,rise(8,16,change),rise(.15f,.35f,rough)});
  return level;
 }
};
inline std::atomic<float> jolt{1},loud{0};                // for the device thread, loudest value since the last tick
// The game skips all vibration while no controller is the last used device, for example after
// a key press or when only a steering wheel is connected. Then any controller slot of the
// game takes the values, a slot without a controller reaches nobody.
inline uint32_t gate(P base,uint32_t id,uint64_t now){
 const bool wheel=fresh(wanted.load(std::memory_order_relaxed),now,150);
 full(base,wheel);
 if(!wheel)return id;
 auto list=reinterpret_cast<P*>(base+devicesRva);
 if(!(id&0xe0)&&(id&0xf00000)!=0xf00000&&isPad(base,list[id&31]))return id;
 for(uint32_t i=0;i<32;++i)if(isPad(base,list[i])){lent.fetch_add(1,std::memory_order_relaxed);return i;}
 return id;
}
inline void take(P base,P device,uint64_t now){
 if(!fresh(wanted.load(std::memory_order_relaxed),now,150)||!isPad(base,device))return;
 float &a=*reinterpret_cast<float*>(device+strongAt),&b=*reinterpret_cast<float*>(device+lightAt);
 strong=part(a);light=part(b);stamp=now;
 if(part(a)>loud.load(std::memory_order_relaxed))loud=part(a);
 frames.fetch_add(1,std::memory_order_relaxed);
 if(a>.001f||b>.001f)seen.fetch_add(1,std::memory_order_relaxed);
 a=b=0;
}
// Turns the two motor values into a vibration around the force of the wheel. Its mean is
// zero, so the pull of the tires stays what it is.
struct Shaker {
 float a=0,b=0,c=0,phaseA=0,phaseB=0,phaseC=0;
 static constexpr float slow=25,quick=45,most=.5f; // Hz, Hz, share of the motor
 static constexpr float popLevel=.14f;            // an exhaust pop next to a full hit, like a quiet road
 static constexpr float quietLevel=.42f,bangLevel=.35f; // rough road, loud sound at 100%
 // Normal driving uses mostly 1 to 3% of the light motor, rarely 15%. A controller lets you feel that, the
 // friction of a wheel swallows it. So low values are raised and high ones stay in order.
 static float feel(float v){v=(part(v)-.0045f)/.9955f;return v>0?std::pow(v,.4f):0.f;}
 // gain: 1 is 100%. strength: Force Feedback, so a strong motor with a low setting shakes less.
 // base: the force already on the wheel. Near the limit there is less room for the vibration.
 float step(float dt,float strongMotor,float lightMotor,float gain,float strength,float base,bool on,float popGain=0,bool popOn=false,float moved=1){
  if(!(dt>0)||!std::isfinite(strongMotor+lightMotor+gain+strength+base+popGain+moved)){a=b=c=0;return 0;}
  dt=std::min(dt,.02f);
  auto follow=[&](float& v,float to){v+=(to-v)*-std::expm1(-dt/(to>v?.012f:.045f));if(to<=0&&v<.002f)v=0;};
  // Loud without a movement of the car: a sound like exhaust or tires, which has its own setting.
  auto mix=[&](float v,float quiet){
   const float rest=std::max(0.f,v-quiet)*(1-std::clamp(moved,0.f,1.f));
   return std::max(0.f,gain)*(v-rest)+std::max(0.f,popGain)*bangLevel*rest;
  };
  follow(a,on?mix(feel(strongMotor),0):0.f);follow(b,on?mix(feel(lightMotor),quietLevel):0.f);follow(c,on&&popOn?popLevel:0.f);
  if(c<=0)phaseC=0;
  if(a<=0&&b<=0)phaseA=phaseB=0;
  if(a<=0&&b<=0&&c<=0)return 0;
  phaseA=std::fmod(phaseA+slow*dt,1.f);phaseB=std::fmod(phaseB+quick*dt,1.f);phaseC=std::fmod(phaseC+quick*dt,1.f);
  const float force=std::min(most,1.1f*std::max(0.f,strength));
  // The limit follows both settings, or strong hits would feel the same at 100 and 200%.
  const float limit=std::min(.8f,std::min(most,1.25f*std::max(0.f,strength))*std::max({1.f,gain,popGain}));
  const float room=std::min(limit,std::max(0.f,1-fabsf(base)));
  // All together never ask for more than the room.
  const float high=force*a,low=force*b,snap=force*std::max(0.f,popGain)*c,sum=high+low+snap,scale=sum>room?room/sum:1.f;
  if(sum*scale>top.load(std::memory_order_relaxed))top=sum*scale;
  return scale*(high*std::sin(phaseA*6.2831853f)+low*std::sin(phaseB*6.2831853f)+snap*std::sin(phaseC*6.2831853f));
 }
};
}
