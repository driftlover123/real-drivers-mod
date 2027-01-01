#pragma once
#include <cstring>
#include "effects.h"
// Turns the game's first person view toward the direction of travel. The camera of
// type 0xa2e92989 rebuilds its axes in every frame (game+0x420c260). At the end of
// that function the hook turns them around the vertical axis of the car. The game
// adds shakes afterwards. Looking around with the stick or the mouse stays with the
// game and comes on top, and the turn can never add up over several frames.
namespace driverLook {
using P=uintptr_t;
constexpr int hookRva=0x420c5eb,startRva=0x420c260,frameRva=0xabbef44,stepRva=0xabbef4c;
constexpr float pi=3.14159265f;
inline float ramp(float v,float from,float to){
 v=std::clamp((v-from)/(to-from),0.f,1.f);return v*v*(3-2*v);
}
// View angle from the nose, positive to the left: a share of the slip angle plus the
// steering wish (-1 to 1, left positive) times its own angle. The limit holds the sum.
// Forward and side speed are in the car's own frame, side is positive to the right.
struct Taste {float share=.5f,steerDeg=15,limitDeg=75;};
inline float wish(float stick){
 const float size=std::clamp((fabsf(stick)-.12f)/.88f,0.f,1.f);
 return std::copysign(size,stick);
}
inline float aim(float forward,float side,float steer,Taste taste){
 if(!(taste.limitDeg>0))return 0;
 const float speed=hypotf(forward,side);
 float travel=0;
 if(speed<150.f){
  const float slip=atan2f(-side,forward)*180/pi,size=fabsf(slip);
  // Ignore the small slip of normal corners and very slow driving. Rolling backward
  // would flip the view between both sides, so it returns to the front.
  travel=slip*taste.share*ramp(speed,1.5f,4.f)*ramp(size,2,8)*(1-ramp(size,115,155));
 }
 if(!(fabsf(steer)<=1))steer=0;
 return std::clamp(travel+steer*taste.steerDeg,-taste.limitDeg,taste.limitDeg)*pi/180;
}
struct Turn {
 effects::Follower view;
 // Share of our own field of view. It fades so that aiming does not jump.
 float lens=0;
 unsigned tick=0;bool used=false;
 // One step per game frame, no matter how often the game asks for the camera.
 float step(unsigned now,float dt,float target,float follow,bool order=true){
  if(used&&now==tick)return view.value;
  if(!used||now-tick>30){view={};lens=0;}
  used=true;tick=now;
  if(dt>0)view.step(target,.30f/follow,3.2f*follow,std::min(dt,.1f));
  if(dt>0)lens+=((order?1.f:0.f)-lens)*(-expm1f(-std::min(dt,.1f)/.08f));
  return view.value;
 }
};
inline Turn turn;
inline std::atomic<float> target{0},follow{1},upX{0},upY{0},upZ{1},shown{0};
// Zero keeps the field of view of the game.
inline std::atomic<float> fov{0},gameFov{0};
inline std::atomic<uint64_t> stamp{0};
inline std::atomic<unsigned> frames{0};
// Right, forward and up are three rows of the camera. The fourth lane stays.
inline void rotate(P cam,const float (&axis)[3],float angle){
 const float c=cosf(angle),s=sinf(angle);
 for(int at:{0x20,0x30,0x40}){
  float v[3];memcpy(v,reinterpret_cast<void*>(cam+at),12);
  const float along=(v[0]*axis[0]+v[1]*axis[1]+v[2]*axis[2])*(1-c);
  const float out[3]={v[0]*c+(axis[1]*v[2]-axis[2]*v[1])*s+axis[0]*along,
   v[1]*c+(axis[2]*v[0]-axis[0]*v[2])*s+axis[1]*along,
   v[2]*c+(axis[0]*v[1]-axis[1]*v[0])*s+axis[2]*along};
  memcpy(reinterpret_cast<void*>(cam+at),out,12);
 }
}
// Returns the field of view that the game is about to store.
inline float frame(P cam,unsigned tick,float dt,uint64_t now,float lens=50){
 // Without a fresh order from the script the view goes back to the front.
 const bool fresh=now-stamp.load(std::memory_order_relaxed)<250;
 const float angle=turn.step(tick,dt,fresh?target.load(std::memory_order_relaxed):0.f,follow.load(std::memory_order_relaxed),fresh);
 const float own=fov.load(std::memory_order_relaxed);
 gameFov=lens;
 if(own>=30&&own<=130)lens+=(own-lens)*turn.lens;
 shown=angle;frames.fetch_add(1,std::memory_order_relaxed);
 if(fabsf(angle)<.0005f)return lens;
 float axis[3]={upX,upY,upZ};
 const float length=std::sqrt(axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2]);
 if(!(length>.5f&&length<2.f))return lens;
 for(float& v:axis)v/=length;
 rotate(cam,axis,angle);
 return lens;
}
}
