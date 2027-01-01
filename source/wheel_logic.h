#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
// Steering wheels, pedals, shifters and handbrakes next to the controller. The
// learning steps and the finite effect length come from LIMP MODE (wheel_input.gd,
// limp_ffb.cpp). Nothing in this file touches a device or the game.
namespace wheelIn {
constexpr int maxDevices=8,axisCount=8,buttonCount=144; // 128 buttons and 4 hats
struct Reading {
 char key[24]{};   // vendor:product, #2 for a second one of the same kind
 char name[48]{};
 bool force=false; // has a motor that accepted our effect
 // Why there is no force. Shown for the device that steers.
 enum Trouble:unsigned char {None,NoDriver,Busy,Failed,Copy};
 Trouble trouble=None;
 long error=0;     // result of DirectInput for Failed
 float axis[axisCount]{};
 uint64_t buttons[3]{};
 bool button(int i)const{return i>=0&&i<buttonCount&&((buttons[i/64]>>(i%64))&1);}
};
struct Frame {
 int count=0;
 Reading device[maxDevices];
 const Reading* find(const char* key)const{
  for(int i=0;i<count;++i)if(!strcmp(device[i].key,key))return &device[i];
  return nullptr;
 }
};
enum Item {Steering,Throttle,Brake,Clutch,Handbrake,ShiftUp,ShiftDown,ManualMode,
 Gear1,Gear2,Gear3,Gear4,Gear5,Gear6,Gear7,GearR,
 Horn,Lights,LookBack,NextCamera,ExitCar,NextRadio,PrevRadio,NextTrack,TurnLeft,TurnRight,Hazard,HighBeam,InteriorLight,
 Roof,Windows,Hood,Trunk,Engine,Repair,Flip,CinematicCam,ChaseSwitch,HudSwitch,Nitro,OpenMap,Items};
struct Slot {const char* title;const wchar_t* file;const char* control;};
// The last column is the action of the game that a button triggers. From Horn on nullptr means
// that act() in wheel_drive.h does the work.
constexpr Slot slots[]={
 {"Steering",L"Steering",nullptr},{"Throttle",L"Throttle",nullptr},{"Brake",L"Brake",nullptr},
 {"Clutch",L"Clutch",nullptr},{"Handbrake",L"Handbrake",nullptr},
 {"Upshift",L"Upshift",nullptr},{"Downshift",L"Downshift",nullptr},{"Manual / Automatic",L"ManualMode",nullptr},
 {"Gear 1",L"Gear1",nullptr},{"Gear 2",L"Gear2",nullptr},{"Gear 3",L"Gear3",nullptr},{"Gear 4",L"Gear4",nullptr},
 {"Gear 5",L"Gear5",nullptr},{"Gear 6",L"Gear6",nullptr},{"Gear 7",L"Gear7",nullptr},{"Reverse Gear",L"GearReverse",nullptr},
 {"Horn",L"Horn","INPUT_VEH_HORN"},{"Headlights",L"Headlights","INPUT_VEH_HEADLIGHT"},
 {"Look Behind",L"LookBehind","INPUT_LOOK_BEHIND"},{"Change Camera",L"ChangeCamera","INPUT_NEXT_CAMERA"},
 {"Enter / Exit",L"EnterExit","INPUT_VEH_EXIT"},{"Next Radio",L"NextRadio","INPUT_VEH_NEXT_RADIO"},
 {"Previous Radio",L"PreviousRadio","INPUT_VEH_PREV_RADIO"},{"Next Track",L"NextRadioTrack","INPUT_VEH_NEXT_RADIO_TRACK"},
 {"Turn Signal Left",L"TurnSignalLeft","INPUT_VEH_INDICATOR_LEFT"},{"Turn Signal Right",L"TurnSignalRight","INPUT_VEH_INDICATOR_RIGHT"},
 {"Hazard Lights",L"HazardLights",nullptr},{"Flash High Beams",L"FlashHighBeams",nullptr},{"Interior Light",L"InteriorLight",nullptr},
 {"Convertible Roof",L"ConvertibleRoof","INPUT_VEH_ROOF"},{"Windows",L"Windows",nullptr},{"Hood",L"Hood",nullptr},{"Trunk",L"Trunk",nullptr},
 {"Engine On / Off",L"EngineOnOff",nullptr},{"Instant Repair",L"InstantRepair",nullptr},{"Flip Car",L"FlipCar",nullptr},{"Cinematic Camera",L"CinematicCamera","INPUT_CINEMATIC_CAM"},
 {"Chase Cam On / Off",L"DriftChaseCam",nullptr},{"HUD On / Off",L"HudOnOff",nullptr},
 {"Nitro Boost",L"NitroBoost","INPUT_VEH_CAR_BOOST"},{"Open Map",L"OpenMap","INPUT_MAP"}
};
static_assert(sizeof slots/sizeof*slots==Items);
constexpr bool analog(int item){return item>=0&&item<=Handbrake;}
constexpr uint32_t joaat(const char* s){
 uint32_t h=0;
 for(;*s;++s){h+=uint32_t(*s>='A'&&*s<='Z'?*s+32:*s);h+=h<<10;h^=h>>6;}
 h+=h<<3;h^=h>>11;return h+(h<<15);
}
static_assert(joaat("throttle")==0xEA0151DC&&joaat("INPUT_VEH_HORN")==0x63a0d258);
struct Bind {
 enum Kind {None,Axis,Button};
 char device[24]{};
 int kind=None,index=0;
 float rest=0,end=1; // pedals and levers only
 bool invert=false;
 bool same(const Bind& b)const{return kind&&kind==b.kind&&index==b.index&&!strcmp(device,b.device);}
};
// What the car gets: 0 to 1, steering from -1 (right) to 1 (left).
inline float valueOf(const Bind& b,const Frame& f,bool steering=false){
 const Reading* d=b.kind?f.find(b.device):nullptr;
 if(!d)return 0;
 if(b.kind==Bind::Button)return d->button(b.index)!=b.invert?1.f:0.f;
 if(b.index<0||b.index>=axisCount)return 0;
 const float raw=d->axis[b.index];
 // Some drivers report exactly zero until a pedal has moved for the first time.
 if(!std::isfinite(raw)||raw==0)return 0;
 // DirectInput counts every wheel from left to right.
 if(steering)return std::clamp(b.invert?raw:-raw,-1.f,1.f);
 if(fabsf(b.end-b.rest)<.1f)return 0;
 const float part=(raw-b.rest)/(b.end-b.rest);
 return std::clamp(((b.invert?1-part:part)-.04f)/.92f,0.f,1.f);
}
inline void describe(const Bind& b,char (&out)[40]){
 if(b.kind==Bind::Axis)sprintf_s(out,"Axis %d",b.index+1);
 else if(b.kind==Bind::Button&&b.index>=128){
  constexpr const char* side[]={"Up","Right","Down","Left"};
  sprintf_s(out,"Hat %s",side[b.index%4]);
 }else if(b.kind==Bind::Button)sprintf_s(out,"Button %d",b.index+1);
 else strcpy_s(out,"Unbound");
}
inline void write(const Bind& b,char (&out)[96]){
 if(b.kind==Bind::Axis)sprintf_s(out,"%s Axis %d %.3f %.3f%s",b.device,b.index+1,b.rest,b.end,b.invert?" Inverted":"");
 else if(b.kind==Bind::Button)sprintf_s(out,"%s Button %d%s",b.device,b.index+1,b.invert?" Inverted":"");
 else strcpy_s(out,"Unbound");
}
inline Bind parse(const char* text){
 Bind b;char kind[12]{};int index=0;float rest=0,end=1;
 int n=sscanf_s(text,"%23s %11s %d %f %f",b.device,unsigned(sizeof b.device),kind,unsigned(sizeof kind),&index,&rest,&end);
 if(n>=3&&!strcmp(kind,"Button")&&index>=1&&index<=buttonCount)b.kind=Bind::Button;
 else if(n==5&&!strcmp(kind,"Axis")&&index>=1&&index<=axisCount&&fabsf(rest)<=1.01f&&fabsf(end)<=1.01f)b.kind=Bind::Axis;
 else return {};
 b.index=index-1;b.rest=rest;b.end=end;b.invert=strstr(text,"Inverted")!=nullptr;
 return b;
}
// Finds the axis or button that the player moves for one item.
struct Learn {
 int item=-1;
 uint64_t began=0,buttonAt=0,lastAt=0;
 Bind button;
 struct Track {char key[24]{};float start[axisCount]{};uint64_t pressed[3]{};int moved=-1;float lo=0,hi=0,last=0,still=0;} track[maxDevices];
 int known=0;
 bool active()const{return item>=0;}
 void begin(int which,uint64_t now){*this={};item=which;began=lastAt=now;}
 void cancel(){*this={};}
 // 0 keeps waiting, 1 found, -1 gave up after 15 s.
 int step(const Frame& f,uint64_t now,Bind& out){
  if(!active())return 0;
  const float dt=float(now-lastAt)*.001f;lastAt=now;
  const bool late=now-began>15000;
  auto finish=[&](const Track& t,float rest,float end){
   out={};strcpy_s(out.device,t.key);out.kind=Bind::Axis;out.index=t.moved;out.rest=rest;out.end=end;
   cancel();return 1;
  };
  for(int i=0;i<f.count;++i){
   const Reading& d=f.device[i];
   Track* t=nullptr;
   for(int k=0;k<known;++k)if(!strcmp(track[k].key,d.key))t=&track[k];
   if(!t){
    if(known==maxDevices)continue;
    t=&track[known++];strcpy_s(t->key,d.key);
    memcpy(t->start,d.axis,sizeof t->start);memcpy(t->pressed,d.buttons,sizeof t->pressed);
    continue;
   }
   if(item!=Steering&&!button.kind)for(int b=0;b<buttonCount;++b){
    const bool before=(t->pressed[b/64]>>(b%64))&1;
    if(d.button(b)&&!before){
     strcpy_s(button.device,d.key);button.kind=Bind::Button;button.index=b;buttonAt=now;break;
    }
   }
   for(int w=0;w<3;++w)t->pressed[w]&=d.buttons[w];
   if(!analog(item))continue;
   // Where the axis stands before it moves is its rest. The player may hold the
   // lever as long as they like. Zero before the first report is no position.
   for(int a=0;a<axisCount;++a)if(t->start[a]==0)t->start[a]=d.axis[a];
   if(item==Steering){
    for(int a=0;a<axisCount;++a)if(fabsf(d.axis[a]-t->start[a])>=.12f){t->moved=a;return finish(*t,0,1);}
    continue;
   }
   if(t->moved<0){
    for(int a=0;a<axisCount;++a)if(fabsf(d.axis[a]-t->start[a])>=.5f){
     t->moved=a;t->lo=std::min(t->start[a],d.axis[a]);t->hi=std::max(t->start[a],d.axis[a]);t->last=d.axis[a];break;
    }
    continue;
   }
   const float v=d.axis[t->moved],rest=t->start[t->moved];
   t->lo=std::min(t->lo,v);t->hi=std::max(t->hi,v);
   t->still=fabsf(v-t->last)<.02f?t->still+dt:0;t->last=v;
   if(t->still>=.4f||late)return finish(*t,rest,t->hi-rest>rest-t->lo?t->hi:t->lo);
  }
  if(button.kind){
   // A handbrake can press a button and move an axis. The axis is better.
   bool moving=false;
   for(int k=0;k<known;++k)moving=moving||track[k].moved>=0;
   if(!moving&&now-buttonAt>=(analog(item)?500u:0u)){out=button;cancel();return 1;}
  }
  if(late){cancel();return -1;}
  return 0;
 }
};
// The device that was used last drives. Only then the wheel gets any force.
struct Source {
 bool wheel=false;
 float before[5]{};
 bool seeded=false;
 uint64_t settle=0;
 bool update(uint64_t now,bool other,const float (&v)[5]){
  if(!seeded){memcpy(before,v,sizeof before);seeded=true;}
  if(other){
   wheel=false;settle=now+400;
  }else if(!wheel&&now>=settle){
   for(int i=0;i<5;++i)if(fabsf(v[i]-before[i])>(i==Steering?.03f:.1f))wheel=true;
   return wheel;
  }
  if(!wheel)memcpy(before,v,sizeof before);
  return wheel;
 }
};
// The game's automatic picks its direction from the sign of the throttle.
struct AutoPedals {
 bool reverse=false;
 uint64_t stopped=0;
 float throttle=0,brake=0;
 void update(uint64_t now,float gas,float pedal,float forward){
  if(!reverse){
   const bool still=pedal>.1f&&gas<.1f&&forward<.5f;
   if(!still)stopped=0;
   else if(!stopped)stopped=now;
   if(stopped&&now-stopped>=150)reverse=true;
  }else if((gas>.1f&&forward>-.5f)||forward>2.f){reverse=false;stopped=0;}
  throttle=reverse?-pedal:gas;
  brake=reverse?gas:pedal;
 }
};
// Gear lever with one position per gear. Free lever means neutral, after a pause
// that lets it pass through the middle.
struct Gate {
 int last=0;
 bool used=false;
 uint64_t changed=0,retry=0;
 int delta(uint64_t now,int lever,int gear,int top,bool paddles){
  if(lever!=last){last=lever;changed=now;retry=0;used=used||lever;}
  else if(paddles)used=false;
  if(!used||(!lever&&now-changed<300))return 0;
  const int goal=std::min(lever,top);
  if(goal==gear||now<retry)return 0;
  retry=now+400;
  return goal-gear;
 }
};
// Paddles and the gear lever switch from automatic to manual. A lever that is already in
// a gear while nobody listens (menu, shop, on foot, just loaded) must not do that.
struct GearWish {
 int last=0;
 bool known=false;
 bool step(bool listen,int lever,bool paddles){
  const bool moved=known&&lever&&lever!=last;
  last=lever;known=listen;
  return listen&&(moved||paddles);
 }
};
inline float rise(float from,float to,float x){
 const float t=std::clamp((x-from)/(to-from),0.f,1.f);return t*t*(3-2*t);
}
// Pulls the wheel to the angle that the front wheels would take on their own.
// Positions and force are positive to the left, full travel is 1.
// Curve of the fine range, both -1 to 1. center is the slope around the middle. Below 1
// small turns steer less, the end stays the same.
inline float curved(float turn,float center){
 turn=std::clamp(turn,-1.f,1.f);
 return turn*(center+(1.f-center)*turn*turn);
}
// The fine range sits around the hands-off angle, not around the middle of the wheel. On a
// straight both are the same, in a slide the fine range moves along. turn and neutral are
// shares of the full lock, end is the turn at the stop of the wheel. Beyond the curve, and
// at the stop, the steering is where a linear one would be. The result can exceed the lock.
inline float around(float turn,float neutral,float center,float end){
 neutral=std::clamp(neutral,-1.f,1.f);
 const float off=turn-neutral,room=off*neutral>0?std::min(1.f,end-fabsf(neutral)):1.f;
 if(room<.001f||fabsf(off)>=room)return turn;
 return neutral+room*curved(off/room,center);
}
// The turn that gives this share of the full lock on the fixed curve.
inline float uncurved(float share,float center){
 share=std::clamp(share,-1.f,1.f);
 float low=0,high=1;
 for(int i=0;i<18;++i){const float half=.5f*(low+high);(curved(half,center)<fabsf(share)?low:high)=half;}
 return std::copysign(.5f*(low+high),share);
}
// How the turn of the wheel becomes an angle of the front wheels. direct is a fixed linkage:
// one turn of the wheel is always the same angle, no matter what the car does. Without it
// the fine range moves along with the hands-off angle (model v0.1.0).
struct Road {
 float lock=57,center=1,ratio=1; // full lock in degrees, slope around the middle, gain
 float slide=0;                  // 0 in grip, 1 in a full slide
 float share=1;                  // sideShare
 bool direct=false;
 // goal is the turn that the wheel has hands off.
 float raw(float turn,float goal)const{return direct?lock*curved(turn*ratio,center):lock*around(turn*ratio,goal*ratio,center,std::max(1.f,ratio));}
 // Angle of the front wheels, and the same for the goal itself.
 float degrees(float turn,float goal)const{return std::clamp(raw(turn,goal),-lock,lock);}
 float neutral(float goal)const{return direct?lock*curved(goal*ratio,center):lock*std::clamp(goal*ratio,-1.f,1.f);}
 // Turn of the wheel for a share of the full lock.
 float turnFor(float part)const{return std::clamp((direct?uncurved(part,center):part)/ratio,-1.f,1.f);}
 // Distance for the force. It uses the curve of the steering, like a real linkage: where
 // the wheel steers finer it has more leverage and feels lighter. The lock is no limit.
 float gap(float turn,float goal)const{return neutral(goal)-raw(turn,goal);}
};
// Side force of the front tires for their slip angle in degrees, 1 is the set force.
// Only the slip counts, never how far the wheel is turned. It rises with the grip of
// the tire and never stops rising, so more understeer always pushes back more.
inline float sideForce(float slip){
 // Measured in the game: normal corners run at 1 to 3 degrees and the grip of the
 // front ends near 4 to 5. The set force is reached there.
 return std::tanh(slip/3.5f)+.02f*slip;
}
// Slip angle in degrees of a rolling wheel. side is positive to the right, as is the
// result. Rolling backward aligns to the same line.
// Understeer. Measured in the game: the front tires reach their full side force near 6 to
// 8 degrees of slip and hold it from there on. The driver feels the limit because the wheel
// gets light: from 5 degrees on the self-aligning force fades, at 12 it is down to 30%.
inline float bite(float slip){
 return 1-.7f*rise(5.f,12.f,fabsf(slip));
}
inline float slipAngle(float side,float ahead){
 return std::atan2(ahead<0?-side:side,std::max(fabsf(ahead),1.5f))*57.29578f;
}
// Share of a deviation from the hands-off position that ends up as side force, from
// speed in m/s. A steady corner has v * v * angle / wheelbase of side acceleration and
// the front tires need one degree of slip for 2.6 m/s2. So a tight turn at walking
// pace is light and the same angle at speed is heavy.
inline float sideShare(float speed){
 return speed*speed/(speed*speed+387.f);
}
// The hands-off steering in a slide belongs to the car, as with a released stick. The
// driver steers away from it, and over these degrees at the front wheels the force builds
// up to the set value. A small part overcomes the friction of the wheel. power: 1 is 100%.
constexpr float assistRoom=25;
inline float assistForce(float degrees,float power){
 const float part=std::clamp(degrees/assistRoom,-1.f,1.f),set=std::max(0.f,power),friction=.12f*std::min(1.f,4*set);
 return friction*std::tanh(degrees/3)+(set-friction)*part*(.5f+.5f*fabsf(part));
}
// The force of a slide. It always pulls to the hands-off angle itself, with the full set
// force from 25 degrees on, no matter where the front wheels are. A hand that turns away
// feels only the distance. A wheel on its way there is slowed in time to stop at the goal.
// speeds in half turns per second, power: 1 is 100%.
constexpr float motorGain=6.75f; // half turns per second squared at full force, from a TX
inline float slideForce(const Road& road,float turn,float speed,float goal,float goalSpeed,float power){
 const float gap=road.gap(turn,goal),side=std::clamp(gap*.5f,-1.f,1.f),motor=std::min(1.f,power);
 const float toward=(speed-goalSpeed)*side,allowed=std::sqrt(1.2f*motorGain*motor*fabsf(goal-turn));
 const float brake=toward>0?.3f*toward+3*std::max(0.f,toward-allowed):.1f*toward;
 return std::clamp(assistForce(gap,power)-std::copysign(1.f,side)*std::clamp(brake,-.05f,std::max(.3f,motor)),-1.f,1.f);
}
// Model v0.1.0 only. The front wheels follow the steering wheel. Only the quick part of the hands-off
// angle is added, the part a motor is too slow for, like a yaw that starts suddenly. It
// fades within quickTime while the wheel catches up. It never steers away from the
// hands-off angle or past it. No guess about the hands of the driver: whatever switches
// between two angles shakes the front wheels.
constexpr float quickTime=.8f;
struct Quick {
 float slow=0;bool running=false;
 // Hands-off angle and turn of the wheel in degrees at the front wheels.
 float step(float dt,float goal,float wheel){
  if(!std::isfinite(goal+wheel)||!(dt>=0)){running=false;return 0;}
  if(!running){running=true;slow=goal;}
  slow+=(goal-slow)*-std::expm1(-dt/quickTime);
  const float gap=goal-wheel;
  return std::clamp(goal-slow,std::min(0.f,gap),std::max(0.f,gap));
 }
};
// Checks the motor without driving. A driver can take every command and still move nothing, then no
// error shows up anywhere. So the wheel is pushed gently to both sides, and its own axis has to
// answer. If it does not, the next way to make the effect gets its turn.
struct MotorTest {
 enum Result {None,Running,Works,Reversed,Still,Unclear,NoMotor};
 Result result=None;
 bool next=false;                 // asks for the next way, the caller takes it back
 int tried=0,part=0,side=0,moved[2]{};
 float time=0,calm=0,missing=0,last=0,from=0;
 bool running()const{return result==Running;}
 void begin(float turn){*this={};result=Running;last=turn;}
 void rest(){part=0;time=calm=0;}
 float step(float dt,float turn,bool ready){
  if(result!=Running)return 0;
  if(!(dt>0)||!std::isfinite(turn))return 0;
  dt=std::min(dt,.05f);
  if(!ready){rest();side=0;last=turn;if((missing+=dt)>6)result=NoMotor;return 0;}
  missing=0;time+=dt;
  if(!part){
   calm=fabsf(turn-last)<.02f*dt?calm+dt:0;last=turn;
   if(calm>=.3f||time>2.5f){part=1;time=0;from=turn;}
   return 0;
  }
  // 0.012 is about five degrees of a 900 degree wheel. The push grows slowly and ends at once.
  const float way=turn-from;
  if(fabsf(way)<.012f&&time<1.5f)return (side?-1.f:1.f)*std::min(.5f,time*.5f);
  moved[side]=way>=.012f?1:way<=-.012f?-1:0;last=turn;rest();
  if(!side++)return 0;
  side=0;
  // A positive force pushes to the left.
  if(moved[0]<0&&moved[1]>0)result=Works;
  else if(moved[0]>0&&moved[1]<0)result=Reversed;
  else if(moved[0]||moved[1])result=Unclear;
  else if(++tried<3)next=true;
  else result=Still;
  return 0;
 }
};
struct Force {
 float level=0,speed=0,goal=0,last=0,fade=0,wanted=0,sinceGoal=0,rampLeft=0,goalSpeed=0;
 bool running=false;
 void reset(){*this={};}
 // weight: 0 at rest to 1 while driving. strength and damping: 1 is 100%.
 // weight: speed, load and bite of the front wheels.
 float step(float dt,float position,float target,float weight,float strength,float damping,bool on,const Road& road={}){
  if(!(dt>0)||!std::isfinite(position+target+weight+strength+damping+road.lock+road.slide+road.share)){return level=0;}
  dt=std::min(dt,.05f);
  if(!on){
   // Fades out quickly and starts softly the next time.
   running=false;fade=0;
   level*=std::exp(-dt/.03f);
   if(fabsf(level)<.003f)level=0;
   return level;
  }
  if(!running){running=true;last=position;goal=wanted=target;speed=sinceGoal=rampLeft=goalSpeed=0;}
  const float follow=-std::expm1(-dt/.015f);
  speed+=((position-last)/dt-speed)*follow;last=position;
  // The goal arrives in steps, once per script tick. Walk to it until the next one is
  // due, otherwise every step can be felt in the wheel.
  sinceGoal+=dt;
  if(target!=wanted){wanted=target;rampLeft=std::clamp(sinceGoal,.012f,.04f);sinceGoal=0;}
  const float before=goal;
  goal+=(wanted-goal)*(rampLeft>dt?dt/rampLeft:1.f);rampLeft=std::max(0.f,rampLeft-dt);
  goalSpeed+=((goal-before)/dt-goalSpeed)*-std::expm1(-dt/.05f);
  fade=std::min(1.f,fade+dt/.4f);
  // One set force for everything. In grip it comes from the side force of the front
  // tires, in a slide from the distance to the hands-off steering. The goal moves in grip
  // because the car follows the wheel. Chasing it there would start a weave, so only the
  // wheel is damped.
  const float slide=std::clamp(road.slide,0.f,1.f),power=std::max(0.f,strength);
  const float pull=sideForce(road.share*road.gap(position,goal));
  const float drag=damping*std::sqrt(std::max(0.f,strength)*std::max(1.f,2.f*strength))*speed;
  const float drift=power>0?slideForce(road,position,speed,goal,goalSpeed,power):0.f;
  level=std::clamp(((pull*strength*weight-drag)*(1-slide)+drift*slide)*fade,-1.f,1.f);
  return level;
 }
};
// Model Tire Force. What the front tires give the steering column. All of it comes from the
// physics step of the game, there is no hands-off angle and no target in it. side is the real
// side force of both front tires, 1 is the grip limit at the usual load. tail is the part of
// it that acts behind the middle of the contact patch, see tailShare. slip is the angle from
// the wheels to the way they really travel, in degrees. turn is the steering wheel that the
// physics step has used, speed is m/s. Left is positive, a positive force pulls to the left.
struct Tires {float side=0,tail=0,slip=0,turn=0,speed=0;};
// Pneumatic trail: full at small slip and gone when the tire slides. This is why a real
// wheel gets light before the front lets go.
inline float tailShare(float slip){return 1-rise(1.f,10.f,fabsf(slip));}
// One front axle. force is what the ground does to both tires in newton, positive to the
// right, side and ahead are the speeds of the contact patch, usual is the mean front load.
inline Tires tiresOf(float force,float side,float ahead,float usual){
 Tires t;
 if(!(usual>200)||!std::isfinite(force+side+ahead))return t;
 // Rolling backward the caster would turn the wheel around. It aligns to the same line.
 const float way=std::clamp(ahead/1.5f,-1.f,1.f)*rise(.5f,3.f,std::hypot(side,ahead));
 t.slip=-slipAngle(side,ahead);t.speed=fabsf(ahead);
 t.side=std::clamp(force/(1.25f*usual),-1.6f,1.6f)*way;
 t.tail=t.side*tailShare(t.slip);
 return t;
}
// Force of the wheel from the tires: side force times trail. The mechanical trail comes from
// the caster of the front axle and stays in a slide. It swings the wheel into the slide like
// in a real car. strength and caster: 1 is 100%.
// loss: how much of the force goes when the car understeers, 0 to 1.
// center: the axle lifts the car a little when it steers and wants back to the middle. The
// wheel then rests short of the way the front wheels travel. Without it a released wheel gives
// the front no side force at all, and the car straightens out however much throttle it gets.
struct Feel {float loss=.2f,center=.6f;};
struct Rack {
 float level=0,speed=0,last=0,side=0,tail=0,fade=0;
 bool running=false;
 static constexpr float mechanical=.65f,pneumatic=.6f;
 static constexpr float restAngle=15;
 float step(float dt,float turn,const Tires& t,float strength,float caster,float damping,bool on,const Road& road,Feel feel={}){
  if(!(dt>0)||!std::isfinite(feel.loss+feel.center+turn+t.side+t.tail+t.slip+t.turn+t.speed+strength+caster+damping+road.lock))return level=0;
  dt=std::min(dt,.05f);
  if(!on){
   running=false;fade=0;level*=std::exp(-dt/.03f);
   if(fabsf(level)<.003f)level=0;
   return level;
  }
  if(!running){running=true;last=turn;speed=0;side=t.side;tail=t.tail;}
  speed+=((turn-last)/dt-speed)*-std::expm1(-dt/.015f);last=turn;
  // The tires answer once per frame of the game. In between the wheel has moved on and the
  // slip with it. Without this the force comes late and shakes the wheel.
  const float moved=std::clamp(road.degrees(turn,0)-road.degrees(t.turn,0),-6.f,6.f),now=t.slip-moved;
  const float rolling=rise(.5f,3.f,t.speed),more=(std::tanh(now/3.5f)-std::tanh(t.slip/3.5f))*rolling;
  const float follow=-std::expm1(-dt/.01f);
  side+=(t.side+more-side)*follow;
  tail+=((t.side+more)*tailShare(now)-tail)*follow;
  fade=std::min(1.f,fade+dt/.4f);
  // The lever of the linkage. The finer steering around the middle (Center Precision) does
  // not make the wheel lighter there, the driver wants the full force in the middle.
  const float x=std::clamp(turn*road.ratio,-1.f,1.f),fine=road.center+3*(1-road.center)*x*x,lever=std::min(1.5f,road.ratio*std::max(1.f,fine));
  const float angle=road.degrees(turn,0),trail=mechanical*std::max(0.f,caster);
  float pull=side*trail+tail*pneumatic;
  // A pull to the middle while the wheel is turned: a corner or understeer, never a slide.
  // There the loss is set by the driver. In a slide the tires alone decide.
  const float corner=rise(0.f,6.f,side>0?-angle:angle);
  pull+=(side*(trail+pneumatic)*(1-std::clamp(feel.loss,0.f,1.f)*rise(3.f,11.f,fabsf(now)))-pull)*corner;
  // In side force of the tires, so that the place where the wheel rests depends on neither
  // the strength nor the caster. A corner already has its own weight and needs less of it.
  pull-=std::max(0.f,feel.center)*(1-.6f*corner*std::min(1.f,fabsf(side)))*std::tanh(angle/restAngle)*rolling*(trail+pneumatic*tailShare(now));
  pull*=lever;
  // Damping holds the wheel in grip, more at speed, against weaving. While the front tires
  // slide the wheel has to swing freely.
  const float grip=1-std::min(1.f,fabsf(side));
  // The damping rises with the force in the middle, or a loose wheel weaves at speed.
  const float drag=damping*speed*std::max(1.f,1/std::max(.3f,fine))*(.3f+.7f*grip)*(1+3*std::clamp((t.speed-12)/28,0.f,1.f));
  level=std::clamp((pull*std::max(0.f,strength)-drag*std::min(1.f,4*std::max(0.f,strength)))*fade,-1.f,1.f);
  return level;
 }
};
struct Input {
 bool active=false,clutch=false,up=false,down=false,mode=false;
 float steer=0,gas=0,brake=0,hand=0;
 int lever=0;
};
inline Bind binds[Items];
inline Learn learn;
inline const char* message="";
inline Input drive;
inline Frame frame; // copy of the script thread
// Every device keeps its number until the mod is loaded again, also after it was unplugged.
struct Listed {char key[24]{},name[48]{};float axis[axisCount]{};int moved=-1;uint64_t movedAt=0;};
struct Devices {
 static constexpr int most=16;
 Listed list[most];
 int count=0;
 // 1 is the first number, 0 means unknown.
 int number(const char* key)const{
  for(int i=0;i<count;++i)if(!strcmp(list[i].key,key))return i+1;
  return 0;
 }
 Listed* add(const char* key){
  if(const int n=number(key))return &list[n-1];
  if(!*key||count==most)return nullptr;
  auto& d=list[count++];d={};strcpy_s(d.key,key);strcpy_s(d.name,"Unknown device");return &d;
 }
 // Devices that are there come first, then those that only a binding knows.
 void update(const Frame& f,const Bind* bound,int size,uint64_t now){
  if(!f.count)return;
  for(int i=0;i<f.count;++i){
   const auto& from=f.device[i];const bool known=number(from.key)!=0;
   auto* d=add(from.key);if(!d)continue;
   strcpy_s(d->name,*from.name?from.name:"Unknown device");
   for(int a=0;a<axisCount;++a){
    if(!known)d->axis[a]=from.axis[a];
    else if(fabsf(from.axis[a]-d->axis[a])>.04f){d->axis[a]=from.axis[a];d->moved=a;d->movedAt=now;}
   }
  }
  for(int i=0;i<size;++i)if(bound[i].kind)add(bound[i].device);
 }
};
inline Devices devices;
// Where a binding is: number of the device and its button or axis.
inline void place(const Bind& b,char (&out)[40]){
 describe(b,out);
 if(!b.kind)return;
 char input[40];strcpy_s(input,out);
 if(const int n=devices.number(b.device))sprintf_s(out,"#%d %.30s",n,input);
 else sprintf_s(out,"#? %.30s",input);
}
// What the player does with a device right now, empty when nothing.
inline void activity(const Listed& d,const Reading& r,uint64_t now,char (&out)[40]){
 out[0]=0;
 for(int b=0;b<buttonCount;++b)if(r.button(b)){Bind bind;bind.kind=Bind::Button;bind.index=b;describe(bind,out);return;}
 if(d.moved>=0&&now-d.movedAt<700)sprintf_s(out,"Axis %d",d.moved+1);
}
}
