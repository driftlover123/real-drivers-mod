#define NOMINMAX
#include "nativecaller.h"
#include "drift.h"
#include <vector>
#include <algorithm>
#include <cstdio>
#include <iterator>
#include <string>
#include "compat.h"
#include "gear_ratios.h"
using U=uint32_t;
using Id=uint64_t;
using vh::invoke;
constexpr Id player=0x6471F11FF69D8A77ULL, exists=0xD1F0E9882BD42914ULL, car=0xE5D157829F6B52FEULL;
constexpr Id readSlot=0x5F92584040AFFA8BULL, slotOf=0xAC7E989CA0303B7AULL;
constexpr Id fit=0xF8D9720AB9633C40ULL, removeItem=0xBAF45734DD937C4EULL;
struct Part {U hash; int number;};
constexpr Part parts[]={
#include "catalog.inc"
};
struct Axis {
 U slot; const char* name;
 std::vector<Part> list{};
 U initial=0,current=0;
 bool readable=false, captured=false;
 int index()const{
  for(int i=0;i<int(list.size());i++) if(list[i].hash==current)return i;
  return -1;
 }
};
Axis axes[]={
 {0x5DABD1FE,"Front Ride Height"},{0xD2BA6A19,"Rear Ride Height"},
 {0x2709D15C,"Track Width"},{0x45331854,"Front Track Width"},
 {0x7C20A488,"Rear Track Width"},{0x8B99C9BC,"Wheel Spacers"},
 {0xE2CC7268,"Front Spacers"},{0x79259AC6,"Rear Spacers"},
 {0xAFF34718,"Wheel Width"},{0x5B3D6626,"Front Wheel Width"},{0x3E67C803,"Rear Wheel Width"},
 {0x22102152,"Camber"},{0xF75A745A,"Front Camber"},{0x96C92330,"Rear Camber"},
 {0,"Real Driver's Physics"},{0,"Rear Handbrake"},{0,"Steering Lock"},
 {0,"Yaw Correction"},{0,"Stick Speed"},{0,"Speed Threshold"},
 {0,"Extra Steering"},{0,"Countersteer Filter"},{0,"Yaw Inertia"},
 {0,"Dynamic Caster"},{0,"Drift Entry"},{0,"Full Assist"},{0,"Base Grip"},{0,"Slip Grip Loss"},{0,"Rear Lock Grip Loss"},{0,"Throttle + Brake"},{0,"Drift Chase Cam"},{0,"Camera Nose Bias"},{0,"Front Wheel Angle"},{0,"Power After LB / A"},{0,"Automatic Gear Offset"},{0,"Boost Duration"},{0,"Manual Shifts"},{0,"Drivetrain Layout"},{0,"AWD Caster Multiplier"},{0,"AWD Yaw Multiplier"},
 {0,"Tire Squeal Volume"},
 {0,"Camera Distance"},{0,"Camera Height"},{0,"Camera Aim Height"},{0,"Field of View"},{0,"Follow Speed"},
 {0,"HUD Size"},{0,"HUD Speed Unit"},
 {0,"Tire Mark Strength"},{0,"Tire Mark Width"},{0,"Steering Wheel Range"},{0,"AWD Extra Steering"},{0,"Steering Wheel Smoothing"},{0,"First Person Look Limit"},
 {0,"First Person Drift Look"},{0,"First Person Steer Look"},{0,"First Person FOV"},
 {0,"Wheel Input"},{0,"Force Feedback"},{0,"Force Damping"},{0,"Invert Force"},{0,"Steering Ratio"},{0,"Center Precision"},{0,"Wheel Yaw Inertia"},
 {0,"Yaw Brake"},{0,"Yaw Speed Limit"},{0,"Caster Trail"},{0,"Understeer Force Loss"},{0,"Self Centering"},
 {0,"Engine Inertia"},{0,"Clutch Kick"},{0,"Straight Stability"},{0,"Rear Axle Stability"},{0,"HUD"},{0,"Road Vibration"},{0,"Sound Vibration"},{0,"Steering Prediction"},{0,"Test Force"},{0,"Force Method"},{0,"Final Drive"},{0,"Vehicles"},
 {0,"Reverse"},{0,"Gear 1"},{0,"Gear 2"},{0,"Gear 3"},{0,"Gear 4"},{0,"Gear 5"},{0,"Gear 6"},{0,"Gear 7"},{0,"Gear 8"},{0,"Gear 9"},{0,"Gear 10"},
 {0,"Look Sensitivity"},{0,"D-Pad as Controller"}
};
constexpr int count=int(std::size(axes));
constexpr int modeRow=count-80,handRow=modeRow+1,turnRow=handRow+1;
int physicsMode=1,frontBrake=1,cameraMode=0,cameraNose=20,wheelVisual=100;
int cameraDistance=700,cameraHeight=220,cameraAim=80,cameraFov=60,cameraFollow=100;
int hudMode=0,hudSize=100,hudMph=0;
int markStrength=100,markSize=100;
int steeringWheel=900,wheelSmooth=50,fpvLimit=75,fpvShare=40,fpvSteer=5;
// The lowest step keeps the field of view of the game.
constexpr int fpvFovStock=45;
int fpvFov=65;
int wheelEnabled=1,ffbStrength=40,ffbDamping=20,ffbInvert=0,wheelRatio=100,wheelCenter=0,wheelInertia=0,yawBrake=25,yawLimit=90,wheelCaster=100,underLoss=10,selfCenter=30,wheelShake=50,wheelPop=100,wheelLead=0,wheelTest=0,wheelMethod=1;
int engineInertia=0,clutchKick=100,straightHold=100,rearGrip=120;
// Only Tire Force is offered. The other two models stay in the code, and Direct Assist still
// takes over when the hook of the physics step is missing, see steerCar.
constexpr int tireModel=0,savedModel=1,ffbModel=tireModel;
constexpr int wheelTrail=100,wheelYaw=25;
// Physics, chase cam and HUD share the three choices.
constexpr int modeAuto=0,modeOn=1,modeOff=2;
// Highest grip in percent. The step above it is the grip of the game.
constexpr int gripMost=drift::gripMost,gripStock=gripMost+1;
// Kinds of vehicle for the chase cam. Boats and aircraft never have it.
int chaseVehicles=0,lookSpeed=100,wheelDpad=1;
bool layoutFits=true; // four wheels, or unknown
bool chaseSkipped=false; // the vehicle of the player keeps the game's camera
// Motorcycles have two wheels and no reverse gear. wheels: -1 when unknown.
bool chaseFits(int wheels,bool reverse){return chaseVehicles||(reverse&&(wheels<0||wheels>=4));}
bool hudEnabled(bool manualMode){return hudMode==modeOn||(hudMode==modeAuto&&manualMode);}
bool chaseEnabled(bool manualMode){return cameraMode==modeOn||(cameraMode==modeAuto&&manualMode);}
#include "first_person.h"
#include "drift_camera.h"
#include "gear_up.h"
const char* const modeNames[]={"Auto","Always On","Always Off"};
bool physicsActive=false;
int handLock=70,extraLock=100,assist=25,slipLoss=12,lockLoss=50,baseGrip=100,driftCap=25,recoverPower=100,autoGearPlus=0,boostMs=500,stockShifts=1,driveLayout=0,finalDrive=100;
float finalStock=0; // ratio of the car without the mod, 0 while unknown
int gearPercent[gearSet::slots]={100,100,100,100,100,100,100,100,100,100,100}; // 0 is reverse
gearSet::Layout gearShape;
float gearStock[gearSet::limit]{}; // original ratios of the driven car
gearSet::View gearView;
char gearNote[80]="";
const char* const driveNames[]={"Stock","FWD","RWD","AWD"};
int stickRate=180,limitSpeed=30,smoothMs=0,yawInertia=0;
int squealVolume=100;
int trailGain=80,awdCaster=50,awdYaw=50,awdSteer=25,driftStart=7,driftFull=30;
bool yawAvailable=false;
struct Setting {int* value;int step,low,high,reset;unsigned flag;const char* description;};
constexpr const char* gearText="Ratio of this gear only. Higher: more pull, lower top speed. Lower: longer gear. Hold to change faster. Saved for this car.";
Setting settings[]={
 {&physicsMode,1,0,2,1,0,"Drift handling of this mod. Auto: only switches on with manual shifting."},
 {&handLock,10,0,100,70,1,"A / Space locks the rear wheels at 100%."},
 {&extraLock,5,0,120,100,2,"Adds steering range at full lock."},
 {&assist,5,0,200,25,2,"Counters the current yaw rate."},
 {&stickRate,15,15,1080,180,2,"Controls how fast the stick turns the wheels."},
 {&limitSpeed,5,0,300,30,2,"Applies the steering cap at this speed."},
 {&driftCap,1,0,90,25,2,"Limits driver input during a drift."},
 {&smoothMs,5,0,150,0,2,"Smooths automatic countersteering."},
 {&yawInertia,5,0,200,0,0,"Slows the initial yaw response."},
 {&trailGain,5,0,150,80,2,"Steers toward the direction of travel."},
 {&driftStart,1,1,10,7,2,"Starts assistance at this slip angle."},
 {&driftFull,1,12,40,30,2,"Applies full assistance at this slip angle."},
 {&baseGrip,1,40,gripStock,100,4,"Tire grip. Lower slides earlier, higher sticks more."},
 {&slipLoss,1,0,90,12,4,"Grip lost at full tire slip."},
 {&lockLoss,5,0,90,50,4,"Reduces drag when rear wheels lock."},
 {&frontBrake,1,0,1,1,1,"Front only keeps the rear wheels driving."},
 {&cameraMode,1,0,2,0,0,"Auto: only switches on with manual shifting."},
 {&cameraNose,5,0,50,20,0,"Follows the nose most at 90° of slip."},
 {&wheelVisual,5,0,150,100,8,"100% matches the physical wheel angle."},
 {&recoverPower,5,0,100,100,1,"Adds drive after clutch or handbrake release."},
 {&autoGearPlus,1,0,2,0,0,"The automatic drives one or two gears higher than usual, for lower revs and calmer drifts."},
 {&boostMs,100,100,2000,500,1,"Boost starts on release and fades out."},
 {&stockShifts,1,0,1,1,0,"Stock uses the vehicle's forward shift timing."},
 {&driveLayout,1,0,3,0,16,"Front, rear or 50/50 all-wheel. Saved for this car."},
 {&awdCaster,5,0,100,50,2,"Scales Dynamic Caster only on AWD cars."},
 {&awdYaw,5,0,100,50,2,"Scales Yaw Correction only on AWD cars."},
 {&squealVolume,5,0,100,100,0,"Volume of skidding tires. Off mutes the squeal."},
 {&cameraDistance,25,300,1200,700,0,"Distance behind the car."},
 {&cameraHeight,10,50,500,220,0,"Height of the camera above the car's center."},
 {&cameraAim,5,0,250,80,0,"Height of the point the camera looks at."},
 {&cameraFov,5,40,110,60,0,"Wider values show more and feel faster."},
 {&cameraFollow,10,30,300,100,0,"How quickly the view turns with the drift."},
 {&hudSize,5,50,150,100,0,"Size of the tachometer."},
 {&hudMph,1,0,1,0,0,"Speed on the tachometer in km/h or mph."},
 {&markStrength,25,0,500,100,0,"How dark your tire marks are. 100% is original."},
 {&markSize,10,50,300,100,0,"Width of your tire marks. 100% is original."},
 {&steeringWheel,90,0,1080,900,0,"First person turn from lock to lock. Follows the wheels."},
 {&awdSteer,1,0,90,25,2,"Added to Extra Steering on AWD cars."},
 {&wheelSmooth,10,0,100,50,0,"Softens sudden steering wheel movements in first person with controller or keyboard. A real wheel is shown without it."},
 {&fpvLimit,5,0,120,75,0,"Largest angle the first person view turns to a side."},
 {&fpvShare,5,0,100,40,0,"How much the view turns toward the direction of travel."},
 {&fpvSteer,5,0,60,5,0,"Extra view angle at full stick, into your steering."},
 {&fpvFov,5,fpvFovStock,120,65,0,"Field of view in first person while driving."},
 {&wheelEnabled,1,0,1,1,0,"Wheels, pedals and shifters next to the controller."},
 {&ffbStrength,5,0,200,40,0,"How hard the motor of your wheel pulls. Start with 20% and hold the wheel."},
 {&ffbDamping,5,20,100,20,0,"Calms the wheel. Lower it for faster movement."},
 {&ffbInvert,1,0,1,0,0,"Turn on if the wheel pulls to the wrong side."},
 {&wheelRatio,5,50,300,100,0,"How far you turn the wheel for full lock. 100%: its whole travel. 200%: half of it, the car steers twice as fast."},
 {&wheelCenter,5,0,80,0,0,"Makes small turns around the middle finer for calm straight driving. Full lock stays the same. 0% is linear."},
 {&wheelInertia,5,0,200,0,0,"Makes the car heavier to turn: it starts to rotate more slowly. Off is the original feeling."},
 {&yawBrake,5,0,200,25,0,"Brakes how fast the car turns around its own vertical axis when the tail swings out or snaps back. Higher is calmer, lower is livelier."},
 {&yawLimit,5,0,150,90,0,"Highest speed at which the car may swing into or out of a slide, in degrees per second. Lower is calmer. Off: no limit."},
 {&wheelCaster,10,0,200,100,0,"How hard the wheel swings into a slide by itself, like the caster of a real car."},
 {&underLoss,5,0,100,10,0,"How light the wheel gets when the front tires slide in a corner. 0% keeps the full force."},
 {&selfCenter,5,0,100,30,0,"More keeps the wheel closer to the middle in drifts."},
 {&engineInertia,25,0,400,0,16,"Softer throttle, wheelspin builds and fades slower."},
 {&clutchKick,25,0,300,100,16,"Manual mode: tap the clutch while on throttle."},
 {&straightHold,10,0,200,100,0,"Keeps the car from weaving on a straight at speed. It never turns your wheel and is off in slides."},
 {&rearGrip,10,0,200,120,0,"Gives the rear tires more side hold on throttle, so the tail does not wander at speed. Works from about 50 km/h, off in slides."},
 {&hudMode,1,0,2,0,0,"Auto: only shows with manual shifting."},
 {&wheelShake,10,0,200,50,0,"How strong you feel road, curbs and hits on the wheel. The controller stays quiet while the wheel drives."},
 {&wheelPop,10,50,200,100,0,"How strong you feel loud sounds like exhaust and tires on the wheel. They cannot be turned off fully, 50% is the lowest."},
 {&wheelLead,10,0,100,0,0,"Steers the car a little ahead of a turning wheel, to make up for the delay of the game. Too much feels nervous."},
 {&wheelTest,1,0,1,0,0,"Pushes your wheel gently to both sides. Stop the car, take your hands off the wheel and press Right."},
 {&wheelMethod,1,1,3,1,0,"How the force is sent to the wheel driver. Test Force finds the right one by itself."},
 {&finalDrive,5,50,200,100,0,"Differential ratio. Higher: more pull, lower top speed. Lower: longer gears. Saved for this car."},
 {&chaseVehicles,1,0,1,0,0,"Cars Only keeps the game's camera on motorcycles. Boats and aircraft always keep it."},
 {&gearPercent[0],1,50,200,100,0,gearText},
 {&gearPercent[1],1,50,200,100,0,gearText},
 {&gearPercent[2],1,50,200,100,0,gearText},
 {&gearPercent[3],1,50,200,100,0,gearText},
 {&gearPercent[4],1,50,200,100,0,gearText},
 {&gearPercent[5],1,50,200,100,0,gearText},
 {&gearPercent[6],1,50,200,100,0,gearText},
 {&gearPercent[7],1,50,200,100,0,gearText},
 {&gearPercent[8],1,50,200,100,0,gearText},
 {&gearPercent[9],1,50,200,100,0,gearText},
 {&gearPercent[10],1,50,200,100,0,gearText},
 {&lookSpeed,10,10,400,100,0,"How far the right stick and the mouse turn the chase cam. Lower is calmer."},
 {&wheelDpad,1,0,1,1,0,"On: the D-pad of your wheel does the same as on a controller. Off: assign it freely."}
};
// These belong to one car, see drive_memory.h.
bool perCar(const int* v){return v==&driveLayout||v==&finalDrive||(v>=gearPercent&&v<gearPercent+gearSet::slots);}
static_assert(std::size(settings)==count-modeRow);
// Row of each setting, same order as settings[].
namespace opt {
enum Row {Physics=modeRow,HandLock,ExtraLock,YawCorrection,StickSpeed,SpeedThreshold,ExtraSteering,CounterFilter,YawInertia,
 Caster,DriftEntry,FullAssist,Grip,SlipLoss,LockLoss,PedalMix,ChaseCam,NoseBias,WheelAngle,RecoverPower,AutoGear,BoostTime,
 Shifts,Layout,AwdCaster,AwdYaw,Squeal,CamDistance,CamHeight,CamAim,CamFov,CamFollow,HudSize,HudUnit,MarkStrength,MarkWidth,
 CabinRange,AwdSteering,CabinSmooth,FpvLimit,FpvDrift,FpvSteer,FpvFov,WheelInput,ForceStrength,ForceDamping,ForceInvert,
 Ratio,Center,WheelInertia,YawBrake,YawLimit,CasterTrail,UndersteerLoss,SelfCenter,EngineInertia,ClutchKick,Straight,RearAxle,
 HudShow,WheelShake,WheelPop,WheelLead,ForceTest,ForceMethod,FinalDrive,ChaseKinds,GearR,Gear1,Gear10=Gear1+gearSet::most-1,CamLook,WheelDpad,End};
static_assert(End==count);
}
bool raiseAutomatic(bool isManual){return !isManual&&physicsMode==1&&autoGearPlus;}
bool driftEnabled(bool manualMode){return physicsMode==1||(physicsMode==0&&manualMode);}
ULONGLONG settingsChanged=0;
void adjustDrift(int index,int direction){
 auto& setting=settings[index-modeRow];
 auto& value=*setting.value;
 int before=value;
 value=direction?std::clamp(value+direction*setting.step,setting.low,setting.high):setting.reset;
 if(index>=opt::GearR&&index<=opt::Gear10){
  *gearNote=0;
  const int now=value;value=before;
  // Saved gears can cross after new parts. Then every change is allowed.
  const bool fine=gearView.forward&&!gearSet::crossed(gearShape,gearStock,gearPercent);
  value=now;
  if(int bad=fine?gearSet::crossed(gearShape,gearStock,gearPercent):0){
   value=before;sprintf_s(gearNote,"Gear %d has to stay shorter than gear %d. Change the other one first.",bad,bad+1);
  }
 }
 if(value!=before&&!perCar(&value))settingsChanged=GetTickCount64();
 if(&value==&cameraMode)chase::failed=false;
 if(!raiseAutomatic(false))gearUp::clear();
}
Entity active{};
int row=0;
const char* status="Enter a vehicle to adjust fitment.";
struct Pending {int index=-1; U before=0,target=0; ULONGLONG due=0; bool retry=false;} pending;
bool valid(Entity e){return e.valid()&&invoke<BOOL>(exists,e);}
Entity vehicle(){
 auto ped=invoke<Entity>(player);
 if(!valid(ped))return {};
 auto v=invoke<Entity>(car,ped,0);
 return valid(v)?v:Entity{};
}
bool refresh(Axis& a){
 U h=invoke<U>(readSlot,active,Id(a.slot));
 a.readable=h!=a.slot && (!h||invoke<U>(slotOf,Id(h))==a.slot);
 if(a.readable)a.current=h;
 return a.readable;
}
void change(Axis& a,U target){
 if(a.current)invoke<void>(removeItem,active,Id(a.current));
 if(target)invoke<void>(fit,active,Id(target),Id(0));
}
void request(int dir){
 Axis& a=axes[row];
 if(!refresh(a)){status="Unable to read this part.";return;}
 if(!a.captured){a.initial=a.current;a.captured=true;}
 U target=a.initial;
 if(dir){
  if(a.list.empty()){status="No parts available for this slot.";return;}
  int i=a.index();
  int n=int(a.list.size());
  int next=i<0?(dir>0?0:n-1):(i+dir+n)%n;
  target=a.list[next].hash;
 }
 if(target==a.current){status="Already installed.";return;}
 if(target&&invoke<U>(slotOf,Id(target))!=a.slot){status="This part does not fit.";return;}
 pending={row,a.current,target,GetTickCount64()+450,false};
 change(a,target);
 status="Checking part...";
}
void verify(){
 if(pending.index<0||GetTickCount64()<pending.due)return;
 auto& a=axes[pending.index];
 if(!refresh(a))status="Could not verify the part.";
 else if(a.current==pending.target)status=pending.retry?"Part rejected. Original restored.":"Part installed.";
 else if(!pending.retry&&a.current==0&&pending.before){
  pending.retry=true;pending.target=pending.before;pending.due=GetTickCount64()+450;
  change(a,pending.before);status="Restoring previous part...";return;
 }else status=pending.retry?"Check the restored part.":"Vehicle rejected this part.";
 pending={};
}
#include "keys.h"
#include "bindings.h"
#include "addon.h"
#include "settings_file.h"
#include "drive_memory.h"
#include "effects.h"
#include "wheel_drive.h"
#include "tuning_menu.h"
bool press(int key){
 static bool down[256]={};
 bool d=(keys::state(key)&0x8000)!=0;
 bool edge=d&&!down[key];down[key]=d;return edge;
}
#include "tach.h"
#include "final_drive.h"
#include "manual.h"
#include "wheel_car.h"
#include "game_ui.h"
#include "tire_effects.h"
// ViceHook delivers transitions on the script thread, including short taps.
struct MenuInput {
 bool tapped[256]{};
 int captureKey=0;
 WORD previous=0;
 void key(DWORD k,bool repeat,bool released){
  if(k<256&&!repeat&&!released){
   if(binds::capture>=0){if(!captureKey)captureKey=binds::normalize(int(k));}
   else tapped[k]=true;
  }
 }
 bool take(int k){
  bool hit=tapped[k];tapped[k]=false;return hit;
 }
 WORD edges(WORD buttons){
  WORD result=WORD(buttons&~previous);previous=buttons;return result;
 }
} menu;
void keyboard(DWORD key,WORD,BYTE,BOOL,BOOL,BOOL repeat,BOOL released){
 if(!compat::wingvin())menu.key(key,repeat!=0,released!=0); // there tick() polls them
}
void tick(){
 static bool open=false,ready=false;
 static size_t cursor=0;
 DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
 bool focus=pid==GetCurrentProcessId();
 if(compat::wingvin()){
  static keys::Poll poll;
  poll.update(focus,keys::state,[](int k){menu.key(DWORD(k),false,false);});
 }
 VhPad pad{};bool present=getPadState(&pad)!=FALSE;
 if(focus)pad.buttons|=wheelIn::hatButtons();
 WORD edge=menu.edges(pad.buttons);
 // Switched off in Kerosene: everything goes back to the game, like in a game menu.
 if(!addon::on.load()){
  open=false;pending={};binds::capture=-1;binds::message="";wheelIn::learn.cancel();wheelIn::order.on=false;
  menu.captureKey=0;memset(menu.tapped,0,sizeof menu.tapped);
  fpv::update({},false,chase::handle>=0);
  wheelIn::keep(false);wheelIn::sample(false,focus,pad,present);
  manual::update(focus,false,pad,present,true);
  tireFx::update(focus,true);
  return;
 }
 {
  Entity seat=focus?vehicle():Entity{};
  fpv::update(seat.valid()?invoke<Entity>(player):Entity{},seat.valid(),chase::handle>=0);
 }
 if(const int found=wheelIn::order.testMethod.exchange(0);found&&found!=wheelMethod){wheelMethod=found;settingsChanged=GetTickCount64();}
 else wheelIn::order.method=wheelMethod;
 wheelIn::keep(wheelEnabled!=0);
 if(focus&&wheelIn::hats())controls::connectHats();
 const bool blocked=gameUi::blocked(focus,pad);
 if(blocked){
  open=false;binds::capture=-1;binds::message="";wheelIn::learn.cancel();
  // On foot the phone still stops everything.
  if(gameUi::phoneOnly)wheelIn::sample(wheelEnabled!=0,focus,pad,present,true);else wheelIn::drive={};
  wheelIn::order.on=false;
  menu.captureKey=0;memset(menu.tapped,0,sizeof menu.tapped);
  manual::update(focus,false,pad,present,true);
  tireFx::update(focus,true);
  return;
 }
 // With the phone in use the car goes on as before. Controller buttons and keys belong to the phone.
 manual::onPhone=gameUi::call.on;
 if(manual::onPhone){
  open=false;binds::capture=-1;binds::message="";wheelIn::learn.cancel();
  pad.buttons=0;edge=0;menu.captureKey=0;memset(menu.tapped,0,sizeof menu.tapped);
 }
 bool up=menu.take(VK_UP)|menu.take(VK_NUMPAD8)|bool(edge&XINPUT_GAMEPAD_DPAD_UP);
 bool down=menu.take(VK_DOWN)|menu.take(VK_NUMPAD2)|bool(edge&XINPUT_GAMEPAD_DPAD_DOWN);
 bool left=menu.take(VK_LEFT)|menu.take(VK_NUMPAD4)|bool(edge&XINPUT_GAMEPAD_DPAD_LEFT);
 bool right=menu.take(VK_RIGHT)|menu.take(VK_NUMPAD6)|bool(edge&XINPUT_GAMEPAD_DPAD_RIGHT);
 bool reset=menu.take('R');
 bool back=menu.take(VK_BACK)|bool(edge&XINPUT_GAMEPAD_B);
 bool select=menu.take(VK_RETURN)|bool(edge&XINPUT_GAMEPAD_A);
 bool erase=menu.take(VK_DELETE);
 bool home=menu.take(binds::key(binds::Menu));
 // Never two menus at once: Kerosene's menu reads the same arrows and buttons.
 if(addon::opener.host){
  open=home=false;binds::capture=-1;binds::message="";wheelIn::learn.cancel();
 }
 const bool closing=(pad.buttons&(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B))||(keys::state(VK_BACK)&0x8000)||(keys::state(VK_RETURN)&0x8000);
 if(focus&&!open&&addon::opener.take(GetTickCount64(),closing))home=true;
 if(edge&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT|XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B))padHints=true;
 else if(home||up||down||left||right||select||back||reset||erase)padHints=false;
 bool consumed=false;
 int captured=menu.captureKey;menu.captureKey=0;
 if(!focus){binds::capture=-1;binds::message="";wheelIn::learn.cancel();}
 if(focus&&open&&wheelIn::learn.active()){
  consumed=true;
  if(back||home){wheelIn::learn.cancel();wheelIn::message="Cancelled.";}
 }else if(focus&&open&&binds::capture>=0){
  consumed=true;
  int action=binds::capture;
  if(captured==VK_BACK||captured==VK_ESCAPE||(!binds::pad(action)&&back)){
   binds::capture=-1;binds::message="Cancelled.";
  }else if(binds::pad(action)){
   if(edge&XINPUT_GAMEPAD_BACK){binds::capture=-1;binds::message="Cancelled.";}
   else if(edge)binds::change(action,edge);
  }else if(captured)binds::change(action,captured);
 }else if(focus&&home){
  // Opens where it was closed.
  open=!open;consumed=true;binds::message="";wheelIn::message="";
 }else if(focus&&open&&back){
  if(!navigation.back())open=false;
  binds::message="";wheelIn::message="";*gearNote=0;consumed=true;
 }
 if(focus&&open&&!consumed){
  if(up||down){binds::message="";wheelIn::message="";*gearNote=0;}
  navigation.move(up,down);
  // The row decides, not the page: some rows appear on two pages.
  const int at=navigation.item();
  if(at>=pages::firstKey&&at<pages::firstWheel){
   int action=at-pages::firstKey;
   if(reset)binds::change(action,binds::slots[action].initial);
   else if(erase&&binds::optional(action))binds::change(action,0);
   else if(select){binds::capture=action;binds::message="";}
   consumed=true;
  }else if(at>=pages::firstWheel){
   int item=at-pages::firstWheel;
   if(reset||erase)wheelIn::assign(item,{});
   else if(left!=right)wheelIn::flip(item);
   else if(select){wheelIn::learn.begin(item,GetTickCount64());wheelIn::message="";}
   consumed=true;
  }else if(select||(right&&!left))consumed=navigation.enter();
 }
 if(consumed){
  reset=left=right=false;
  memset(menu.tapped,0,sizeof menu.tapped);
 }
 row=navigation.item();
 {
  static gearSet::Hold hold;
  const bool gearRow=focus&&open&&!consumed&&row>=opt::GearR&&row<=opt::Gear10;
  auto held=[](int a,int b){return ((keys::state(a)|keys::state(b))&0x8000)!=0;};
  const bool l=held(VK_LEFT,VK_NUMPAD4)||(pad.buttons&XINPUT_GAMEPAD_DPAD_LEFT),r=held(VK_RIGHT,VK_NUMPAD6)||(pad.buttons&XINPUT_GAMEPAD_DPAD_RIGHT);
  const int again=hold.step(GetTickCount64(),gearRow?int(right)-int(left):0,gearRow?int(r)-int(l):0);
  if(again<0)left=true;else if(again>0)right=true;
 }
 wheelIn::sample(wheelEnabled!=0,focus,pad,present,manual::onPhone);
 manual::update(focus,open||consumed,pad,present,false);
 tireFx::update(focus,false);
 if(!focus)return;
 if(!open&&pending.index<0)return;
 if(!ready){
  bool ok=getGameVersion()==1794606036U;
  for(Id id:{player,exists,car,readSlot,slotOf,fit,removeItem})ok=ok&&nativeExists(id);
  if(!ok){status="Unsupported game build or ViceHook version.";paint();return;}
  ready=true;
 }
 Entity v=vehicle();
 if(v!=active){
  active=v;pending={};
  for(auto& a:axes){a.readable=false;a.current=0;a.captured=a.slot&&v.valid()&&refresh(a);a.initial=a.current;}
  status=v.valid()?"Vehicle detected.":"Enter a vehicle to adjust fitment.";
 }
 verify();
 if(!open||!focus)return;

 if(row>=count){paint();return;}
 if(row>=modeRow){
  if(row==opt::ForceTest){
   if(select||left!=right)wheelIn::askTest(v.valid()&&nativeExists(manual::speedId)?invoke<float>(manual::speedId,v):0);
  }else if(reset||left!=right){
   adjustDrift(row,reset?0:right?1:-1);
   if(row<opt::GearR||row>opt::Gear10){char line[400];sprintf_s(line,"[RealDriversMod] mode=%s frontBrake=%d rear=%d steer=%d assist=%d rate=%d kmh=%d drift=%d smooth=%d inertia=%d trail=%d start=%d full=%d grip=%d loss=%d block=%d power=%d boostMs=%d autoPlus=%d layout=%s final=%d",modeNames[physicsMode],frontBrake,handLock,extraLock,assist,stickRate,limitSpeed,driftCap,smoothMs,yawInertia,trailGain,driftStart,driftFull,baseGrip,slipLoss,lockLoss,recoverPower,boostMs,autoGearPlus,driveNames[driveLayout],finalDrive);logLine(line);}
  }
  paint();return;
 }
 if(active.valid()&&cursor<std::size(parts)){
  for(int k=0;k<24&&cursor<std::size(parts);k++){
   auto p=parts[cursor++];U slot=invoke<U>(slotOf,Id(p.hash));
   for(auto& a:axes)if(slot&&slot==a.slot)a.list.push_back(p);
  }
  status=cursor==std::size(parts)?"Parts ready.":"Loading parts...";
 }else if(active.valid()&&pending.index<0){
  if(left&&!right)request(-1);
  else if(right&&!left)request(1);
  else if(reset)request(0);
  if(left||right||reset){
   char line[180];sprintf_s(line,"[RealDriversMod] %s (%zu): %s",axes[row].name,axes[row].list.size(),status);logLine(line);
  }
 }
 paint();
}
void run(){
 if(binds::oldCopy()){
  logLine("[RealDriversMod " ADDON_VERSION "] Not started: delete AutoTuningPlus.asi, the old version of this mod, then reload");
  for(;;){drawText("Real Driver's Mod: delete the old file AutoTuningPlus.asi from the mods folder.",.03f,.04f,.024f,0xffb52eff,0);scriptWait(0);}
 }
 binds::load();
 int restored=store::load();
 wheelIn::load();
 // Whoever has already assigned the D-pad keeps these bindings.
 {
  wchar_t chosen[8]{};bool taken=false;
  for(const auto& b:wheelIn::binds)taken=taken||hatPad::isHat(b);
  if(taken&&!GetPrivateProfileStringW(store::section,L"WheelDpadAsController",L"",chosen,8,binds::path))wheelDpad=0;
 }
 logLine("[RealDriversMod " ADDON_VERSION "] Script ready");
 compat::describe();
 char line[80];sprintf_s(line,"[RealDriversMod] Settings restored: %d",restored);logLine(line);
 for(;;){tick();store::update(GetTickCount64());scriptWait(0);}
}
// Runs on the script thread. The gearbox getters use thread-local game data, so
// DLL_PROCESS_DETACH is too late to hand the gearbox back.
void unload(){store::update(0,true);padMute::restore(true);wheelIn::stop();manual::wheelRecord::close();driveMemory::flush();tireFx::stop();menuBanner::stop();tach::stop();chase::stop();mouse::stop();manual::release();manual::releaseFinal();controls::set(0);controls::keyboard(false,false);
 // The next copy may only start on the game's original code.
 motor::quit();
 for(int i=0;i<150&&!(motor::gone()&&effects::gone());++i)Sleep(10);
}
BOOL WINAPI DllMain(HMODULE m,DWORD reason,LPVOID){
 if(reason==DLL_PROCESS_ATTACH){unloadHandlerRegister(m,unload);keyboardHandlerRegister(keyboard);scriptRegister(m,run);}
 if(reason==DLL_PROCESS_DETACH){keyboardHandlerUnregister(keyboard);scriptUnregister(m);effects::stop();motor::quit();mouse::stop();manual::release();manual::releaseFinal();controls::set(0);controls::keyboard(false,false);}
 return TRUE;
}





