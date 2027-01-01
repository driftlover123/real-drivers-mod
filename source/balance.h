#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace drift {
inline float curve(float lo,float hi,float x){
 float t=std::clamp((x-lo)/(hi-lo),0.f,1.f);return t*t*(3-2*t);
}
// Road-wheel angle, separate from the automatic yaw correction.
inline float slideAngle(float vx,float vy,float fx,float fy,float speed){
 float v2=vx*vx+vy*vy;
 if(!(v2>=4.f&&v2<=(speed+1)*(speed+1))||!std::isfinite(fx+fy))return 0;
 // Fold reverse travel onto the longitudinal axis. No target yaw or drift angle.
 return atan2f(vx*fy-vy*fx,fabsf(vx*fx+vy*fy))*57.29578f;
}
inline float steeringCap(float kmh,float threshold,float full,float target){
 float blend=threshold<=0?1.f:curve(threshold*.4f,threshold,kmh);
 return full+(std::min(full,target)-full)*blend;
}
struct PedalOverlap {
 bool active=false;
 bool update(float gas,float brake,bool hand){
  float threshold=active?.035f:.08f;
  active=!hand&&gas>threshold&&brake>threshold;
  return active;
 }
};
struct DriverAngle {
 uintptr_t car=0;
 uint64_t stamp=0;
 float degrees=0;
 float update(uintptr_t id,uint64_t now,float raw,float stock,int extra,float kmh,
              int rate,int threshold,int cap,bool keyboard=false){
  if(car!=id||!stamp||now-stamp>180){degrees=0;stamp=now;car=id;}
  float dt=float(now-stamp)*.001f;stamp=now;
  const float full=stock*(1.f+.01f*extra);
  const float allowed=steeringCap(kmh,float(threshold),full,float(cap));
  const float target=std::clamp(raw,-1.f,1.f)*allowed;
  float step=rate*dt;
  degrees=keyboard?target:degrees+std::clamp(target-degrees,-step,step);
  degrees=std::clamp(degrees,-allowed,allowed);
  return degrees/full;
 }
};
// Acts on the yaw rate of the car, once per physics step. Rates in rad/s.
// brake and limit see only the yaw beyond the curve that the car drives: the speed at which
// the slide angle opens or closes. A steady corner or a steady slide has none of it.
struct YawDamper {
 uintptr_t car=0;
 uint64_t stamp=0;
 float seen=0,previous=0,x=0,y=0,z=0,path=0,waited=0,excess=0;
 // rate: yaw around up. v: velocity, up: unit vector, both in the world. brake and inertia
 // in percent, limit in degrees per second, 0 is off. Returns the change of the yaw rate.
 // straight: a second brake in percent that spares the yaw the driver has just steered for,
 // wanted in rad/s, see Straight.
 float step(uintptr_t id,uint64_t now,float dt,float rate,const float* v,const float* up,float brake,float limit,float inertia,float straight=0,float wanted=0){
  if(!id||!(dt>0&&dt<.1f)||!std::isfinite(rate+v[0]+v[1]+v[2]+up[0]+up[1]+up[2])||fabsf(rate)>12.f){*this={};return 0;}
  const float speed2=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
  if(id!=car||now<stamp||now-stamp>100){
   *this={};car=id;stamp=now;seen=previous=path=rate;x=v[0];y=v[1];z=v[2];return 0;
  }
  stamp=now;waited+=dt;
  // The same values again: the physics has not moved on yet.
  if(rate==seen&&v[0]==x&&v[1]==y&&v[2]==z&&waited<.05f)return 0;
  dt=waited;waited=0;
  const float turn=(y*v[2]-z*v[1])*up[0]+(z*v[0]-x*v[2])*up[1]+(x*v[1]-y*v[0])*up[2];
  const float jump=std::hypot(v[0]-x,v[1]-y,v[2]-z);
  x=v[0];y=v[1];z=v[2];seen=rate;
  // An impact turns the velocity at once. That is no curve.
  if(jump<.4f+40*dt)path+=(std::clamp(turn/std::max(speed2,9.f)/dt,-4.f,4.f)-path)*-std::expm1(-dt/.04f);
  const float speed=std::sqrt(speed2),moving=curve(3,6,speed);
  excess=(rate-path)*moving;
  float less=0;
  if(brake>0)less=excess*-std::expm1(-dt*.08f*brake);
  if(straight>0){
   const float own=wanted*excess>0?std::min(fabsf(wanted),fabsf(excess)):0;
   less+=std::copysign(fabsf(excess)-own,excess)*-std::expm1(-dt*.08f*straight);
  }
  const float over=limit>0?fabsf(excess)-limit*.01745329f:0;
  if(over>0){const float cut=over*-std::expm1(-dt/.03f);if(cut>fabsf(less))less=std::copysign(cut,excess);}
  // Inertia takes back a part of each increase of the yaw rate, never of a decrease.
  if(inertia>0){
   const float growth=fabsf(rate)-(rate*previous>0?fabsf(previous):0.f);
   if(growth>0&&growth<.1f+14*dt)less+=std::copysign(growth*inertia/(100+inertia)*curve(.05f,.25f,fabsf(rate))*curve(2,4,speed),rate);
  }
  less=std::clamp(less,-12*dt,12*dt);
  // Never turn the car the other way.
  if(less*rate>0)less=std::copysign(std::min(fabsf(less),fabsf(rate)),less);
  previous=rate-less;
  return -less;
 }
};
// How much of the extra yaw brake for driving straight counts, 0 to 1. The 1:1 wheel has no
// self-alignment of the game, and without it the car swings around the straight line at speed.
// Everything that starts or holds a slide takes the brake away at once. It comes back slowly,
// so that a change of sides does not meet it.
struct Straight {
 uintptr_t car=0;
 float value=0,wanted=0,slow=0;
 static constexpr float share=.4f; // of the yaw rate that the wheels ask for without tire slip
 // Speeds in m/s, angles in degrees, left is positive. spin: how much faster the rear wheels turn than the car
 // travels. busy: handbrake or clutch.
 float step(uintptr_t id,float dt,float speed,float beta,float wheels,float spin,bool busy){
  if(id!=car){car=id;value=0;slow=wheels;}
  if(!(dt>0)||!std::isfinite(speed+beta+wheels+spin)){slow=wanted=0;return value=0;}
  // A new turn of the wheels has to bring the car around at once. Held wheels ask for nothing.
  slow+=(wheels-slow)*-std::expm1(-dt/.4f);
  wanted=share*std::min(speed,60.f)/2.7f*(wheels-slow)*.01745329f;
  const float free=busy?0.f:curve(8,18,speed)*(1-curve(3,7,fabsf(beta)))*(1-curve(5,11,fabsf(wheels)))*(1-curve(3,8,spin));
  value=std::min(free,value+1.5f*std::min(dt,.1f));
  return value;
 }
};
struct Trail {
 int gain=0;
 float stock=38;
 bool forward=true;
 int start=5,full=15;
 float multiplier=1.f;
};
struct Motion {
 uintptr_t car=0;
 uint64_t stamp=0;
 float heading=0,yaw=0,rawYaw=0,blend=0,demand=0,filteredBeta=0,trailDeg=0;
 static float sum(float stick,float rate,float gain,int extra,float alignment=0){
  const float lock=1.f+.01f*extra;
  // Positive game steering and positive yaw both point left.
  const float counter=-rate*.0065f*gain;
  return std::clamp(stick*lock+counter+alignment,-lock,lock);
 }
 void update(uintptr_t id,uint64_t now,float fx,float fy,float stick,float gain,int extra,float beta,int smoothMs=0,Trail trail={}){
  if(!std::isfinite(beta)||!std::isfinite(fx)||!std::isfinite(fy)||!std::isfinite(stick)){*this={};return;}
  float h=atan2f(fy,fx);
  float magnitude=fabsf(beta);
  // Positive beta means the nose points left of the direction of travel.
  // Fade alignment near a sideways spin so it cannot flip at the reverse boundary.
  float target=trail.forward?beta*(1.f-curve(80.f,90.f,magnitude)):0.f;
  if(id!=car||!stamp||now-stamp>180){blend=0;yaw=rawYaw=filteredBeta=0;heading=h;car=id;}
  else if(now>stamp){
   float dt=float(now-stamp)*.001f;
   float rate=std::clamp(remainderf(h-heading,6.2831853f)/dt,-5.f,5.f);
   rawYaw=fabsf(rate)<.012f?0.f:rate;
   // Time constant in ms. Filter across zero as well as same-sign changes.
   float alpha=smoothMs>0?-std::expm1(-dt*1000.f/smoothMs):1.f;
   yaw+=alpha*(rawYaw-yaw);
   filteredBeta+=alpha*(target-filteredBeta);
   if(fabsf(yaw)<.0001f)yaw=0;
   heading=h;
  }
  stamp=now;
  float start=float(trail.start),full=float(trail.full);
  blend=std::clamp(blend,curve(start,full,magnitude),curve(start,full-1.f,magnitude));
  if(!trail.forward||magnitude<=start)filteredBeta=0;
  else if(!smoothMs)filteredBeta=target;
  trailDeg=-filteredBeta*.01f*trail.gain*trail.multiplier;
  float stock=std::isfinite(trail.stock)&&trail.stock>0?trail.stock:38.f;
  demand=sum(stick,yaw,gain,extra,trailDeg/stock);
 }
};
struct Recovery {
 uintptr_t car=0;uint64_t released=0;bool armed=false;
 float update(uintptr_t id,uint64_t now,bool cut,float gas,float brake,int percent,int durationMs){
  if(car!=id){*this={};car=id;}
  if(cut){armed=true;released=0;return 0;}
  if(armed){released=now;armed=false;}
  if(!released)return 0;
  auto elapsed=now-released;
  if(durationMs<=0||elapsed>=uint64_t(durationMs)){released=0;return 0;}
  if(percent<=0||brake>.08f||gas<.1f)return 0;
  float duration=float(durationMs);
  return percent*.01f*gas*(1-curve(duration*(80.f/700.f),duration,float(elapsed)));
 }
};
// A clutch that comes in hard: the free engine takes the driven wheels along. For a moment the
// wheels are driven to a speed between the gearbox and the free engine, against the grip of
// the tires. Speeds in rad/s at the gearbox.
struct ClutchKick {
 static constexpr float least=250.f;
 uintptr_t car=0;unsigned seen=0;uint64_t stamp=0;
 float want=0,time=0,hold=0;bool on=false;
 // Share of the way to the free engine: 60% at 100, 90% at 200, 120% at 300.
 static float part(int percent){const float p=percent*.01f;return p<=1?.6f*p:.3f+.3f*p;}
 // kick: counts the engagements. top: rev limit or 0. inertia: engine and driven wheels in
 // kg m2 at the gearbox. Returns the torque at the gearbox.
 float step(uintptr_t id,uint64_t now,unsigned kick,float speed,float top,int percent,float inertia,float shaft,float dt){
  if(id!=car){*this={};car=id;seen=kick;stamp=now;return 0;}
  if(now-stamp>200)on=false;
  stamp=now;
  if(kick!=seen){
   // A quick tap barely frees the engine, but the clutch still comes in hard.
   float free=std::max(speed,shaft+least);
   if(top>0)free=std::min(free,top);
   seen=kick;time=0;hold=.12f+.0004f*percent;
   want=shaft+part(percent)*(free-shaft);on=percent>0&&want>shaft;
  }
  if(!on)return 0;
  time+=dt;
  if(time>hold||!(inertia>0)){on=false;return 0;}
  return std::max(0.f,want-shaft)*inertia/.02f;
 }
};
// A heavy engine follows the throttle with a delay. Torque in Nm at the gearbox.
struct ThrottleLag {
 uintptr_t car=0;uint64_t stamp=0;float value=0;
 // seconds: time constant when the torque grows. It fades twice as fast.
 float step(uintptr_t id,uint64_t now,float torque,float seconds,float dt,bool direct){
  if(id!=car||now-stamp>100||direct||!(seconds>0)){car=id;stamp=now;return value=torque;}
  stamp=now;
  const float t=fabsf(torque)>fabsf(value)&&torque*value>=0?seconds:.5f*seconds;
  return value+=(torque-value)*-std::expm1(-dt/t);
 }
};
struct RoadSpeed {
 uintptr_t car=0;float last=0,gain=0;
 // Angular acceleration of a wheel that rolls without slip.
 float step(uintptr_t id,float omega,float dt){
  if(id!=car){car=id;last=omega;gain=0;}
  const float now=std::clamp((omega-last)/dt,-60.f,60.f);last=omega;
  return gain+=(now-gain)*-std::expm1(-dt/.05f);
 }
};
struct Driveline {ClutchKick kick;ThrottleLag lag;RoadSpeed road;};
struct Slip {
 float amount=0,blocking=0;
};
inline Slip contactSlip(float tread,float road,float side){
 // Combined slip in the wheel's own contact frame, including reverse travel.
 float ground=sqrtf(road*road+side*side);
 float delta=tread-road;
 float ratio=sqrtf(delta*delta+side*side)/std::max(ground,2.f);
 // Small rolling errors keep full grip. Above that the loss is proportional.
 float amount=std::clamp((ratio-.03f)/.97f,0.f,1.f);
 float braking=(fabsf(road)-fabsf(tread))/std::max(fabsf(road),2.f);
 return {amount,curve(.40f,1.f,braking)};
}
}
