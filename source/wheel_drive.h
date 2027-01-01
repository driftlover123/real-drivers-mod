#pragma once
#include "keys.h"
#include "wheel_device.h"
#include "pad_mute.h"
// Between the devices and the car: bindings in RealDriversMod.ini, which device
// drives right now, and the goal of the force feedback. Script thread only.
namespace wheelIn {
constexpr const wchar_t* section=L"Wheel";
inline void share(){
 AcquireSRWLockExclusive(&lock);steering=binds[Steering];boundTo=hatPad::keysOf(binds);ReleaseSRWLockExclusive(&lock);
}
inline bool save(){
 if(!::binds::path[0])return false;
 bool ok=true;
 for(int i=0;i<Items;++i){
  char text[96];write(binds[i],text);
  wchar_t wide[96]{};for(int n=0;text[n];++n)wide[n]=wchar_t(text[n]);
  ok=WritePrivateProfileStringW(section,slots[i].file,wide,::binds::path)&&ok;
 }
 return ok;
}
inline void load(){
 for(int i=0;i<Items;++i){
  wchar_t wide[96]{};char text[96]{};
  if(::binds::path[0])GetPrivateProfileStringW(section,slots[i].file,L"",wide,96,::binds::path);
  for(int n=0;wide[n];++n)text[n]=wide[n]<128?char(wide[n]):'?';
  binds[i]=parse(text);
 }
 share();
}
inline void assign(int item,const Bind& b){
 // One axis or button serves one item only.
 for(int i=0;i<Items;++i)if(i!=item&&binds[i].same(b))binds[i]={};
 binds[item]=b;share();
 message=save()?(b.kind?"Assigned.":"Cleared."):"Changed for this session. Could not save.";
}
inline bool resync=false; // a value jumped without anyone moving the device
inline void flip(int item){
 if(!analog(item)||!binds[item].kind)return;
 binds[item].invert=!binds[item].invert;share();resync=true;
 message=save()?(binds[item].invert?"Inverted.":"Not inverted."):"Changed for this session. Could not save.";
}
inline void flushNotes(){
 char copy[12][200];int n=0;
 AcquireSRWLockExclusive(&lock);
 n=noteCount;memcpy(copy,notes,sizeof copy);noteCount=0;
 ReleaseSRWLockExclusive(&lock);
 for(int i=0;i<n;++i)logLine(copy[i]);
}
// Keyboard and controller take over at once. Stick and A also work the phone, there they do not count.
inline bool otherInput(const VhPad& pad,bool present,bool phone=false){
 for(int k:{int('W'),int('A'),int('S'),int('D'),VK_SPACE})if(keys::state(k)&0x8000)return true;
 return present&&(pad.leftTrigger>38||pad.rightTrigger>38||(!phone&&(abs(int(pad.thumbLX))>8200||(pad.buttons&XINPUT_GAMEPAD_A))));
}
// Every tick, also while the game shows a menu or loads. The handbrake must never
// act as a gamepad, no matter who has control.
inline bool hats(){return wheelEnabled&&wheelDpad&&boundTo.count;}
// The directions for the menu and the bindings of this mod, as buttons of a controller.
inline WORD hatButtons(){
 if(!hats())return 0;
 AcquireSRWLockShared(&lock);const unsigned hat=hatPad::pressed(shared,boundTo);ReleaseSRWLockShared(&lock);
 return WORD(hatPad::xinput(hat));
}
inline void keep(bool enabled){
 order.hats=enabled&&hats();
 static uint64_t muteAt=0;
 if(GetTickCount64()>=muteAt){muteAt=GetTickCount64()+500;padMute::update(enabled);}
 if(enabled)start();
 else if(threadState.load())heartbeat=0;
 flushNotes();
}
// The test works while standing, also outside of a car.
inline bool testMoving=false;
inline void askTest(float speed){
 testMoving=fabsf(speed)>1.5f;
 if(!testMoving&&order.testState.load()!=MotorTest::Running)order.testAsk++;
}
inline const char* testText(){
 if(!binds[Steering].kind)return "Assign Steering in Wheel Bindings first.";
 switch(order.testState.load()){
 case MotorTest::Running:return "Testing. Do not touch the wheel...";
 case MotorTest::Works:return "The motor works. Now drive with the wheel, not with the controller or W, A, S, D.";
 case MotorTest::Reversed:return "The motor works, but pulls to the wrong side. Change Invert Force in Wheel Bindings.";
 case MotorTest::Still:return "The driver takes the force, but the wheel does not move. Check its power cable, the software of the maker and the strength set there.";
 case MotorTest::Unclear:return "No clear result. Take your hands off the wheel, center it and try again.";
 case MotorTest::NoMotor:return "No force feedback motor. The device panel shows the reason.";
 }
 return testMoving?"Stop the car first.":"";
}
// Once per tick, before the car is updated.
inline void sample(bool enabled,bool focus,const VhPad& pad,bool present,bool phone=false){
 static Source source;
 static bool before[3]={};
 AcquireSRWLockShared(&lock);frame=shared;ReleaseSRWLockShared(&lock);
 devices.update(frame,binds,Items,GetTickCount64());
 if(hats())hatPad::hide(frame,boundTo); // the D-pad is no button for a binding then
 const bool clutchBefore=drive.clutch;
 drive={};
 if(!enabled||!focus){order.on=false;source={};return;}
 auto t=GetTickCount64();
 if(learn.active()){
  order.on=false;
  Bind b;const int item=learn.item,r=learn.step(frame,t,b);
  if(r>0)assign(item,b);
  else if(r<0)message="Nothing moved far enough. Try again.";
  source={};memset(before,1,sizeof before);
  return;
 }
 const float v[5]={valueOf(binds[Steering],frame,true),valueOf(binds[Throttle],frame),valueOf(binds[Brake],frame),
                   valueOf(binds[Clutch],frame),valueOf(binds[Handbrake],frame)};
 const bool was=source.wheel;
 if(resync){source={};resync=false;}
 drive.active=source.update(t,otherInput(pad,present,phone),v);
 if(was!=source.wheel)logLine(source.wheel?"[RealDriversMod] Wheel devices drive":"[RealDriversMod] Controller or keyboard drives, force feedback off");
 drive.steer=v[0];drive.gas=v[1];drive.brake=v[2];drive.hand=v[4];
 drive.clutch=v[3]>(clutchBefore?.35f:.5f);
 bool* edge[3]={&drive.up,&drive.down,&drive.mode};
 for(int i=0;i<3;++i){
  const bool down=valueOf(binds[ShiftUp+i],frame)>.5f;
  *edge[i]=down&&!before[i];before[i]=down;
 }
 for(int g=0;g<8;++g)if(!drive.lever&&valueOf(binds[Gear1+g],frame)>.5f)drive.lever=g==7?-1:g+1;
}
// Functions of the car without a control of their own. pressed is the moment of the press.
struct CarState {Entity car{};bool hazard=false,light=false,windows=false,hood=false,trunk=false,engineOff=false,beam=false;};
inline void act(int item,bool pressed,bool down,Entity v){
 constexpr Id indicators=0x1561A233A564614AULL,fullBeam=0x9408EC238C9C66B2ULL,cabinLight=0x0A0EB658A09199B2ULL,
  windowDown=0x295C2A6C00FD3840ULL,windowIntact=0xC1FA4ED3F186EF59ULL,windowUp=0xDA11EA31D6B94BA3ULL,doorOpen=0x5B98DBEDAAF31C6DULL,doorShut=0xE02F15F695C3DB46ULL,
  engineOn=0x3465D18749B305EBULL;
 static CarState s;
 if(!(s.car==v)){s={};s.car=v;}
 if(item==HighBeam){
  if(down!=s.beam&&nativeExists(fullBeam)){s.beam=down;invoke<void>(fullBeam,v,BOOL(down));}
  return;
 }
 if(!pressed)return;
 auto door=[&](int index,bool& open){
  if(!nativeExists(doorOpen)||!nativeExists(doorShut))return;
  open=!open;
  if(open)invoke<void>(doorOpen,v,index,FALSE,FALSE);else invoke<void>(doorShut,v,index,FALSE);
 };
 switch(item){
 case Hazard:
  if(!nativeExists(indicators))return;
  s.hazard=!s.hazard;for(BOOL side:{FALSE,TRUE})invoke<void>(indicators,v,side,BOOL(s.hazard));break;
 case InteriorLight:
  if(!nativeExists(cabinLight))return;
  s.light=!s.light;invoke<void>(cabinLight,v,BOOL(s.light));break;
 case Windows:
  if(!nativeExists(windowDown)||!nativeExists(windowUp))return;
  s.windows=!s.windows;
  // One by one in both directions. The call for all windows at once lowers them with speed 0
  // instead of the normal speed of the game, while raising them is animated.
  for(int i=0;i<4;++i){
   if(!s.windows)invoke<void>(windowUp,v,i);
   else if(!nativeExists(windowIntact)||invoke<BOOL>(windowIntact,v,i))invoke<void>(windowDown,v,i); // not a broken one
  }
  break;
 case Hood:door(4,s.hood);break;
 case Trunk:door(5,s.trunk);break;
 case Engine:
  if(!nativeExists(engineOn))return;
  // The last value keeps the game from starting it again by itself.
  s.engineOff=!s.engineOff;invoke<void>(engineOn,v,BOOL(!s.engineOff),FALSE,BOOL(s.engineOff));break;
 case Repair:{
  // Same steps as Instant Repair of Kerosene.
  constexpr Id fixed=0x562E51A9867EED7DULL,engine=0x74B9AB107423A466ULL,body=0x0D73985FAA33551BULL,tank=0x1C4136B3954D6E71ULL,dirt=0x116EA2F58A73CB9FULL;
  if(!nativeExists(fixed))return;
  invoke<void>(fixed,v);
  for(Id part:{engine,body,tank})if(nativeExists(part))invoke<void>(part,v,1000.f);
  if(nativeExists(dirt))invoke<void>(dirt,v,0.f);
  s.windows=s.hood=s.trunk=false;break;
 }
 case Flip:{
  // Same as Flip Upright of Kerosene: keeps the direction, takes away pitch and roll.
  constexpr Id rotation=0x3CD34B701F635079ULL,setRotation=0x0121BBE16337CEB2ULL;
  if(!nativeExists(rotation)||!nativeExists(setRotation))return;
  Vector3 turn=invoke<Vector3>(rotation,v,2);
  if(!std::isfinite(turn.z))return;
  turn.x=turn.y=0;invoke<void>(setRotation,v,turn,2,TRUE);break;
 }
 case ChaseSwitch:cameraMode=cameraMode==modeOff?modeOn:modeOff;chase::failed=false;settingsChanged=GetTickCount64();break;
 case HudSwitch:hudMode=hudMode==modeOff?modeOn:modeOff;settingsChanged=GetTickCount64();break;
 default:return;
 }
 char line[100];sprintf_s(line,"[RealDriversMod] Wheel button %s",slots[item].title);logLine(line);
}
// The channels of the car bypass the controls of the game. Other mods ask those controls
// for the pedals, for example Redline for its turbo. So the wheel reports there as well,
// like a controller does. The channels still decide how the car drives. Each value counts for
// one frame only. A released pedal is not sent, so it never holds back another device.
inline void report(float gas,float brake,float hand){
 constexpr Id setControl=0x045C4FA1175DA798ULL,readControl=0xACD84A9C13C36472ULL;
 constexpr const char* names[3]={"INPUT_VEH_ACCELERATE","INPUT_VEH_BRAKE","INPUT_VEH_HANDBRAKE"};
 static uint64_t pressed=0;
 static bool logged=false;
 if(!nativeExists(setControl))return;
 const auto now=GetTickCount64();
 // Once per load, after half a second on the throttle: what do other mods read?
 if(!(gas>.3f))pressed=0;
 else if(!pressed)pressed=now;
 else if(!logged&&now-pressed>500&&nativeExists(readControl)){
  logged=true;
  char line[120];sprintf_s(line,"[RealDriversMod] Wheel pedals for other mods: throttle=%.2f read=%.2f",gas,invoke<float>(readControl,0,joaat(names[0])));logLine(line);
 }
 const float value[3]={gas,brake,hand};
 for(int i=0;i<3;++i)if(value[i]>.02f)invoke<BOOL>(setControl,0,joaat(names[i]),std::min(value[i],1.f));
}
// Only for the log: which action does the game see while the left stick button of the
// controller is held in a car? It is the game's own button for nitro.
inline void watchNitro(const VhPad& pad,bool seated){
 constexpr Id readControl=0xACD84A9C13C36472ULL;
 static uint64_t since=0;static int lines=0;
 if(!seated||!(pad.buttons&XINPUT_GAMEPAD_LEFT_THUMB)){since=0;return;}
 const auto now=GetTickCount64();
 if(!since){since=now;return;}
 if(since==1||now-since<600||lines>=8||!nativeExists(readControl))return;
 since=1;++lines;
 char line[140];sprintf_s(line,"[RealDriversMod] Left stick button held: horn=%.2f boost=%.2f",invoke<float>(readControl,0,joaat("INPUT_VEH_HORN")),invoke<float>(readControl,0,joaat("INPUT_VEH_CAR_BOOST")));logLine(line);
}
// Buttons that stand for an action of the game or the car.
inline void buttons(bool playing,bool seated,Entity v){
 constexpr Id setControl=0x045C4FA1175DA798ULL;
 static bool held[Items]={};
 if(!playing||!frame.count||learn.active())return;
 for(int i=Horn;i<Items;++i){
  const bool down=valueOf(binds[i],frame)>.5f;
  if(!slots[i].control){
   if(seated)act(i,down&&!held[i],down,v);
  }else if(down&&(seated||i==ExitCar)&&nativeExists(setControl)){
   const uint32_t action=i==ExitCar&&!seated?joaat("INPUT_ENTER"):joaat(slots[i].control);
   const BOOL taken=invoke<BOOL>(setControl,0,action,1.f);
   if(!held[i]){char line[120];sprintf_s(line,"[RealDriversMod] Wheel button %s accepted=%d",slots[i].title,int(taken));logLine(line);}
  }
  held[i]=down;
 }
}
// Row text below the menu.
inline const char* hint(int item){
 static char text[120];
 if(learn.item==item)return item==Steering?"Turn the wheel. Backspace cancels.":
  analog(item)?"Press or pull fully, then release. Or press a button.":wheelDpad?"Press a button on your device. For the D-pad turn off D-Pad as Controller first.":"Press a button on your device. Backspace cancels.";
 if(*message)return message;
 const Bind& b=binds[item];
 if(!b.kind){
  if(!frame.count)return "No wheel, pedals or shifter detected.";
  if(item==ManualMode)return "Switches between manual and automatic. Any button works.";
  if(item==Roof)return "Hold the button. Only for cars with a folding roof.";
  if(item==Repair)return "Repairs and cleans the car at once.";
  if(item==Nitro)return "Hold the button. Only for cars with nitro.";
  if(item==OpenMap)return "Opens the map. Close it with the controller or keyboard.";
  if(item==Flip)return "Puts the car back on its wheels.";
  if(item==HighBeam)return "High beams stay on while you hold the button.";
  if(item==ChaseSwitch)return "Switches Drift Chase Cam: Always On or Always Off.";
  if(item==HudSwitch)return "Switches the HUD: Always On or Always Off.";
  return "Enter assigns. Works next to the controller.";
 }
 const Reading* d=frame.find(b.device);
 if(!d)return "This device is not connected right now.";
 if(wheelDpad&&hatPad::isHat(b))return "Paused while D-Pad as Controller is on.";
 const float v=valueOf(b,frame,item==Steering);
 if(item==Steering)sprintf_s(text,"%.40s: %s %.0f%%",d->name,v<0?"right":"left",fabsf(v)*100);
 else if(!analog(item))sprintf_s(text,"%.40s: %s",d->name,v>.5f?"pressed":"not pressed");
 else sprintf_s(text,"%.40s: %.0f%%",d->name,v*100);
 return text;
}
}
