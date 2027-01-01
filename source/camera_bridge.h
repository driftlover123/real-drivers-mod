#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "mouse_look.h"
// Scripts miss whole frames now and then. The engine still updates the scripted
// camera in those frames (game+0x15adc20) and carries its position with the car,
// but the view direction came from the script, at a slightly different moment in
// every frame. This hook runs the direction filter once per game frame instead.
namespace bridge {
constexpr int updateRva=0x15adc20,frameRva=0xabbef44,stepRva=0xabbef4c;
constexpr int rightRow=0x20,forwardRow=0x30,upRow=0x40,offsetRow=0x2f0;
// Camera position relative to the car in metres and how quickly it follows.
struct Rig {float distance=6.5f,height=2.4f,aim=.95f,follow=1;};
struct Pose {
 uintptr_t cam=0;
 float heading=0,pitch=0,aim=0,slope=0,arm=1,yaw=0,tilt=0;
 Rig rig{};
};
struct View {float eye[3],right[3],forward[3],up[3];};
inline std::atomic_flag busy=ATOMIC_FLAG_INIT;
inline Pose pose;
inline std::atomic<uintptr_t> camera{0};
inline std::atomic<bool> fresh{false},moved{false},ready{false};
inline std::atomic<unsigned> updates{0},filled{0},mismatches{0};
inline View shown{};
inline unsigned lastTick=0;
// Shared with the script side, which takes over when the hook is not available.
inline void advance(float& heading,float& pitch,float aim,float slope,float dt,float follow=1){
 dt*=follow;
 float turn=remainderf(aim-heading,6.2831853f)*(-expm1f(-dt/.18f));
 heading+=std::clamp(turn,-2.8f*dt,2.8f*dt);
 float tilt=(slope-pitch)*(-expm1f(-dt/.20f));
 pitch+=std::clamp(tilt,-1.45f*dt,1.45f*dt);
}
// Looking around with the right stick or the mouse, on top of the travel direction.
// Holds while the car stands. While driving it returns to the travel direction.
// The game's camera turns 0.0006 rad per mouse count with the driver's settings. The stick
// speed is an estimate until the log has measured the game's camera, see GameLook.
struct Look {
 static constexpr float mouseTurn=.0006f,stickYaw=1.6f,stickTilt=.9f;
 float yaw=0,tilt=0,toYaw=0,toTilt=0,rest=0;
 float rateX=0,rateY=0,share=1; // share: Look Sensitivity
 bool moving=false;
 static float stick(int raw){
  float v=std::clamp(raw/32767.f,-1.f,1.f),a=std::max(0.f,(fabsf(v)-.20f)/.80f);
  return std::copysign(a*a*.6f+a*.4f,v);
 }
 // Right and up are positive for the stick, mouse counts grow right and down.
 void step(float dt,long mouseX,long mouseY){
  if(!(dt>0))return;
  bool used=rateX!=0||rateY!=0||mouseX||mouseY;
  toYaw-=(rateX*stickYaw*dt+mouseX*mouseTurn)*share;
  toTilt+=(rateY*stickTilt*dt-mouseY*mouseTurn)*share;
  rest=used?0.f:rest+dt;
  if(rest>1.2f&&moving){
   float back=-expm1f(-dt/.40f);
   toYaw-=std::clamp(toYaw*back,-2.4f*dt,2.4f*dt);
   toTilt-=std::clamp(toTilt*back,-1.2f*dt,1.2f*dt);
  }
  toTilt=std::clamp(toTilt,-1.f,.30f);
  float follow=-expm1f(-dt/.045f);
  yaw+=(toYaw-yaw)*follow;tilt+=(toTilt-tilt)*follow;
  // Take the short way back after a full turn.
  float turn=toYaw-remainderf(toYaw,6.2831853f);
  toYaw-=turn;yaw-=turn;
 }
};
inline Look look;
// Never flips over the car on a steep slope.
inline float tilted(float pitch,float tilt){return std::clamp(pitch+tilt,-1.15f,1.f);}
inline void point(const Pose& p,float distance,float height,float* out){
 float pitch=tilted(p.pitch,p.tilt),heading=p.heading+p.yaw;
 float run=distance*cosf(pitch)-height*sinf(pitch);
 out[0]=cosf(heading)*run;out[1]=sinf(heading)*run;
 out[2]=distance*sinf(pitch)+height*cosf(pitch);
}
// Same geometry as chase::update: eye, pivot, aim point, yaw zero looks along +Y.
inline View view(const Pose& p){
 View v{};float eye[3],pivot[3],target[3];
 point(p,-p.rig.distance,p.rig.height,eye);point(p,0,1.f,pivot);point(p,2.f,p.rig.aim,target);
 for(int i=0;i<3;i++)v.eye[i]=pivot[i]+(eye[i]-pivot[i])*p.arm;
 float x=target[0]-v.eye[0],y=target[1]-v.eye[1],z=target[2]-v.eye[2];
 float yaw=atan2f(-x,y),tilt=atan2f(z,hypotf(x,y));
 float cy=cosf(yaw),sy=sinf(yaw),cp=cosf(tilt),sp=sinf(tilt);
 v.right[0]=cy;v.right[1]=sy;
 v.forward[0]=-sy*cp;v.forward[1]=cy*cp;v.forward[2]=sp;
 v.up[0]=sy*sp;v.up[1]=-cy*sp;v.up[2]=cp;
 return v;
}
inline bool near3(uintptr_t at,const float* want){
 float have[3];memcpy(have,reinterpret_cast<void*>(at),sizeof have);
 for(int i=0;i<3;i++)if(!(fabsf(have[i]-want[i])<.005f))return false;
 return true;
}
inline bool matches(uintptr_t cam,const View& v){
 return near3(cam+offsetRow,v.eye)&&near3(cam+rightRow,v.right)&&
        near3(cam+forwardRow,v.forward)&&near3(cam+upRow,v.up);
}
// Unevenness the frame-time display cannot show: car travel per game second that
// jumps between frames, and game time that differs from real time.
struct Motion {
 float last[4]{},speed=0;
 bool have=false;
 std::chrono::steady_clock::time_point wall{};
};
inline Motion motion;
inline std::atomic<unsigned> uneven{0},offbeat{0};
inline void measure(uintptr_t cam,float dt){
 auto now=std::chrono::steady_clock::now();
 float real=std::chrono::duration<float>(now-motion.wall).count();
 uintptr_t body=0;memcpy(&body,reinterpret_cast<void*>(cam+0x258),8);
 if(!body||!(dt>.001f&&dt<.1f)){motion={};return;}
 float at[4];memcpy(at,reinterpret_cast<void*>(body+0x70),16);
 if(motion.have){
  if(real<.2f&&fabsf(real-dt)>.004f)offbeat.fetch_add(1);
  // The fourth lane holds the map tile. Skip the frame that crosses into another.
  if(!memcmp(&at[3],&motion.last[3],4)){
   float speed=std::hypot(at[0]-motion.last[0],at[1]-motion.last[1],at[2]-motion.last[2])/dt;
   if(motion.speed>5.f&&fabsf(speed-motion.speed)>.12f*motion.speed)uneven.fetch_add(1);
   motion.speed=speed;
  }else motion.speed=0;
 }
 memcpy(motion.last,at,16);motion.have=true;motion.wall=now;
}
// True while the hook owns offset and rotation. The script then only sends targets.
inline std::atomic<bool> driving{false};
inline int idle=0;
inline void lock(){while(busy.test_and_set(std::memory_order_acquire)){}}
inline void unlock(){busy.clear(std::memory_order_release);}
// Returns false when the script has to set the pose itself this time.
inline bool steer(uintptr_t cam,float aim,float slope,float arm,float& heading,float& pitch,Rig rig={}){
 lock();
 bool ok=cam&&driving&&cam==pose.cam;
 if(ok){pose.aim=aim;pose.slope=slope;pose.arm=arm;pose.rig=rig;idle=0;heading=pose.heading;pitch=pose.pitch;}
 unlock();
 return ok;
}
// The script has just set this pose through natives.
inline void publish(const Pose& p){
 lock();
 if(p.cam!=pose.cam)motion={};
 driving=false;pose=p;fresh=p.cam!=0;camera=p.cam;idle=0;
 unlock();
}
inline void clear(){publish({});moved=false;}
inline void lookInput(float x,float y,bool moving,float share=1){
 lock();look.share=share;look.rateX=x;look.rateY=y;look.moving=moving;unlock();
}
// Current view offset. Without the hook the script advances it itself.
inline void lookNow(bool advanceHere,float dt,float& yaw,float& tilt){
 lock();
 if(advanceHere)look.step(dt,mouse::x.exchange(0),mouse::y.exchange(0));
 yaw=look.yaw;tilt=look.tilt;
 unlock();
}
inline void lookReset(){lock();look={};mouse::discard();unlock();}
inline void write(uintptr_t cam,const View& v){
 memcpy(reinterpret_cast<void*>(cam+offsetRow),v.eye,12);
 memcpy(reinterpret_cast<void*>(cam+rightRow),v.right,12);
 memcpy(reinterpret_cast<void*>(cam+forwardRow),v.forward,12);
 memcpy(reinterpret_cast<void*>(cam+upRow),v.up,12);
}
// Runs at the start of the engine's update, before it reads offset and rotation.
// One step per game frame in game time, no matter when or whether scripts ran.
inline void frame(uintptr_t cam,unsigned tick,float dt){
 if(!cam||cam!=camera.load())return;
 if(busy.test_and_set(std::memory_order_acquire))return;
 if(cam==pose.cam&&(fresh||tick!=lastTick)){
  updates.fetch_add(1);measure(cam,dt);lastTick=tick;
  if(fresh.exchange(false)){
   // Take over only when the pose set by natives reads back as expected.
   shown=view(pose);
   driving=matches(cam,shown);
   if(!driving)mismatches.fetch_add(1);
  }else if(driving){
   if(!matches(cam,shown)){driving=false;moved=true;mismatches.fetch_add(1);}
   else if(dt>0&&dt<=.1f&&idle<8){
    if(idle++)filled.fetch_add(1);
    advance(pose.heading,pose.pitch,pose.aim,pose.slope,dt,pose.rig.follow);
    look.step(dt,mouse::x.exchange(0),mouse::y.exchange(0));
    pose.yaw=look.yaw;pose.tilt=look.tilt;
    shown=view(pose);write(cam,shown);moved=true;
   }
  }
 }
 unlock();
}
}
