#pragma once
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <cwctype>
#pragma comment(lib,"dinput8.lib")
#pragma comment(lib,"dxguid.lib")
#pragma comment(lib,"ole32.lib")
#include "drift.h"
#include "hat_pad.h"
#include "game_rumble.h"
// Reads the devices with DirectInput and drives the motor of the wheel. All of it
// runs on a thread of its own: neither a slow driver nor a new device can hold up
// a frame of the game. Devices are searched only when Windows reports a change.
namespace wheelIn {
struct Order {
 std::atomic<float> goal{0},weight{0},strength{0},damping{0},lock{57},center{1},ratio{1},slide{0},share{1},caster{1},loss{.2f},selfCenter{.6f},shake{0},pop{0};
 std::atomic<float> lead{0};                         // seconds to look ahead
 std::atomic<int> method{1};                         // way to make the effect, counted from 1
 std::atomic<unsigned> testAsk{0};
 std::atomic<int> testState{0},testMethod{0};        // MotorTest::Result, and the way that worked
 std::atomic<bool> on{false},invert{false},direct{false},tires{false};
 std::atomic<uint64_t> stamp{0};
 std::atomic<bool> hats{false};                      // the D-pad works like the one of the controller
};
inline Order order;
inline std::atomic<uint64_t> heartbeat{0},retryAt{0};
inline std::atomic<int> threadState{0};      // 0 none, 1 running
inline std::atomic<bool> motorOpen{false};
inline std::atomic<float> motorLevel{0};
inline std::atomic<unsigned> motorSends{0},motorErrors{0};
inline SRWLOCK lock=SRWLOCK_INIT;            // shared, steering, notes
inline Frame shared;
inline hatPad::Keys boundTo;                  // devices with a binding
inline Bind steering;
inline char notes[12][200];
inline int noteCount=0;
inline void note(const char* text){
 AcquireSRWLockExclusive(&lock);
 if(noteCount<12)strcpy_s(notes[noteCount++],text);
 ReleaseSRWLockExclusive(&lock);
}
namespace device {
constexpr DWORD effectMs=4000,rerunMs=2500; // Thrustmaster drivers ignore endless effects
struct Dev {
 IDirectInputDevice8W* dev=nullptr;
 IDirectInputEffect* effect=nullptr;
 HWND window=nullptr;
 GUID id{};
 Reading now;
 bool motor=false,seen=false;
 DWORD offset=~0u,object=0;   // motor axis: place in our data format, and ID of the object
 int way=0,tries=0,misses=0;  // how the effect is made, failed openings, failed updates in a row
 HRESULT last=1;
 uint64_t openAt=0,startedAt=0,sentAt=0;
 long sent=0;
 void closeEffect(){
  if(effect){effect->Stop();effect->Unload();effect->Release();effect=nullptr;}
  now.force=false;startedAt=0;sent=0;
 }
 void close(){
  closeEffect();
  if(dev){dev->Unacquire();dev->Release();dev=nullptr;}
 }
};
inline LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
 // Broadcast to every top level window when a device comes or goes.
 if(m==WM_DEVICECHANGE){SetWindowLongPtrW(w,GWLP_USERDATA,1);return TRUE;}
 return DefWindowProcW(w,m,a,b);
}
// Pads that speak XInput already reach the game.
inline bool gamepad(IDirectInputDevice8W* dev){
 DIPROPGUIDANDPATH p{};
 p.diph={sizeof p,sizeof p.diph,0,DIPH_DEVICE};
 if(FAILED(dev->GetProperty(DIPROP_GUIDANDPATH,&p.diph)))return false;
 for(wchar_t* c=p.wszPath;*c;++c)*c=wchar_t(towlower(*c));
 return wcsstr(p.wszPath,L"ig_")!=nullptr;
}
// dwOfs of the enumeration counts in the order of the device, not in our data format. Wheels
// that do not report X first (some Logitech and Fanatec) got the force on a wrong axis.
inline DWORD formatOffset(const GUID& g){
 const struct {const GUID& g;DWORD at;} known[]={{GUID_XAxis,DIJOFS_X},{GUID_YAxis,DIJOFS_Y},{GUID_ZAxis,DIJOFS_Z},
  {GUID_RxAxis,DIJOFS_RX},{GUID_RyAxis,DIJOFS_RY},{GUID_RzAxis,DIJOFS_RZ}};
 for(const auto& k:known)if(IsEqualGUID(k.g,g))return k.at;
 return ~0u;
}
struct Actuator {DWORD offset=~0u,object=0;int marked=0;bool any=false;};
inline BOOL CALLBACK findActuator(const DIDEVICEOBJECTINSTANCEW* o,void* out){
 auto& a=*static_cast<Actuator*>(out);
 const bool x=IsEqualGUID(o->guidType,GUID_XAxis)!=0,mark=(o->dwFlags&DIDOI_FFACTUATOR)!=0;
 if(mark)a.marked++;
 // Takes the X axis when there is one, otherwise the first motor. Some drivers mark no axis.
 const bool better=!a.any?mark||x:x&&(mark||!a.marked);
 if(better||(mark&&a.marked==1&&!(a.any&&x))){a.offset=formatOffset(o->guidType);a.object=o->dwType;a.any=true;}
 return DIENUM_CONTINUE;
}
inline HRESULT setWord(IDirectInputDevice8W* dev,REFGUID what,DWORD value){
 DIPROPDWORD p{};p.diph={sizeof p,sizeof p.diph,0,DIPH_DEVICE};p.dwData=value;
 return dev->SetProperty(what,&p.diph);
}
// Another program, or the launcher, holds the motor.
inline bool busy(HRESULT r){return r==DIERR_OTHERAPPHASPRIO||r==DIERR_NOTEXCLUSIVEACQUIRED;}
inline void letGo(Dev& d){
 d.closeEffect();d.dev->Unacquire();
 d.dev->SetCooperativeLevel(d.window,DISCL_NONEXCLUSIVE|DISCL_BACKGROUND);
 d.dev->Acquire();
}
constexpr int ways=3;
inline HRESULT makeEffect(Dev& d,int way){
 // 0 place in the data format, 1 ID of the object, 2 like 0 with a direction of its own
 if(way!=1&&d.offset==~0u)return DIERR_OBJECTNOTFOUND;
 DWORD axis=way==1?d.object:d.offset;LONG direction=way==2?1:0;DICONSTANTFORCE force{0};
 DIEFFECT e{};e.dwSize=sizeof e;e.dwFlags=DIEFF_CARTESIAN|(way==1?DIEFF_OBJECTIDS:DIEFF_OBJECTOFFSETS);
 e.dwDuration=effectMs*1000;e.dwGain=DI_FFNOMINALMAX;e.dwTriggerButton=DIEB_NOTRIGGER;
 e.cAxes=1;e.rgdwAxes=&axis;e.rglDirection=&direction;
 e.cbTypeSpecificParams=sizeof force;e.lpvTypeSpecificParams=&force;
 return d.dev->CreateEffect(GUID_ConstantForce,&e,&d.effect,nullptr);
}
// Opening the motor also switches off the centering spring of the device. Without
// that a Logitech wheel can be too stiff to assign.
inline HRESULT openMotor(Dev& d,HWND window){
 d.dev->Unacquire();
 HRESULT r=d.dev->SetCooperativeLevel(window,DISCL_EXCLUSIVE|DISCL_BACKGROUND);
 if(SUCCEEDED(r)){setWord(d.dev,DIPROP_AUTOCENTER,DIPROPAUTOCENTER_OFF);r=d.dev->Acquire();}
 if(SUCCEEDED(r)){
  d.dev->SendForceFeedbackCommand(DISFFC_RESET);
  d.dev->SendForceFeedbackCommand(DISFFC_SETACTUATORSON);
  // The reset can bring the centering spring back, and a driver may refuse the
  // property while the device is acquired. So switch it off once more in between.
  d.dev->Unacquire();
  const HRESULT spring=setWord(d.dev,DIPROP_AUTOCENTER,DIPROPAUTOCENTER_OFF);
  const HRESULT gain=setWord(d.dev,DIPROP_FFGAIN,DI_FFNOMINALMAX);
  r=d.dev->Acquire();
  d.dev->SendForceFeedbackCommand(DISFFC_SETACTUATORSON);
  DIPROPDWORD p{};p.diph={sizeof p,sizeof p.diph,0,DIPH_DEVICE};p.dwData=99;
  const HRESULT back=d.dev->GetProperty(DIPROP_AUTOCENTER,&p.diph);
  static DWORD told=98;
  if(p.dwData!=told){
   told=p.dwData;char line[190];
   sprintf_s(line,"[RealDriversMod] Centering spring of the wheel: value=%lu (0 is off) set=%08lX read=%08lX gain=%08lX acquire=%08lX",p.dwData,static_cast<unsigned long>(spring),static_cast<unsigned long>(back),static_cast<unsigned long>(gain),static_cast<unsigned long>(r));note(line);
  }
 }
 if(SUCCEEDED(r)){
  // Drivers differ in what they accept. The way that worked last comes first.
  HRESULT first=S_OK;
  for(int n=0;n<ways;++n){
   const int way=(d.way+n)%ways;
   r=makeEffect(d,way);
   if(SUCCEEDED(r)&&d.effect){d.way=way;break;}
   if(!n)first=FAILED(r)?r:E_FAIL;
   if(d.effect){d.effect->Release();d.effect=nullptr;}
   r=first;
  }
 }
 if(SUCCEEDED(r)&&d.effect){d.now.force=true;d.now.trouble=Reading::None;d.now.error=0;d.misses=0;return S_OK;}
 // Without the motor the axes still work.
 letGo(d);
 if(SUCCEEDED(r))r=E_FAIL;
 d.now.trouble=busy(r)?Reading::Busy:Reading::Failed;d.now.error=r;
 return r;
}
inline void sendForce(Dev& d,float level,uint64_t now){
 if(!d.effect)return;
 const long value=std::lround(std::clamp(level,-1.f,1.f)*DI_FFNOMINALMAX);
 const bool start=!d.startedAt||now-d.startedAt>=rerunMs;
 if(!start&&std::labs(value-d.sent)<20&&(value||!d.sent)&&now-d.sentAt<1000)return;
 DICONSTANTFORCE force{value};
 DIEFFECT e{};e.dwSize=sizeof e;e.cbTypeSpecificParams=sizeof force;e.lpvTypeSpecificParams=&force;
 HRESULT r=d.effect->SetParameters(&e,DIEP_TYPESPECIFICPARAMS|DIEP_NORESTART);
 if(FAILED(r))r=d.effect->SetParameters(&e,DIEP_TYPESPECIFICPARAMS);
 // Counts as a success, but nothing reached the wheel because the motor is not ours any more.
 if(r==DI_DOWNLOADSKIPPED)r=DIERR_NOTEXCLUSIVEACQUIRED;
 if(SUCCEEDED(r)&&start){r=d.effect->Start(1,0);if(SUCCEEDED(r))d.startedAt=now;}
 d.sentAt=now;
 if(SUCCEEDED(r)){d.sent=value;d.misses=0;motorSends++;return;}
 motorErrors++;
 if(!d.misses++){char line[140];sprintf_s(line,"[RealDriversMod] Force feedback %s update failed way=%d hr=%08lX",d.now.key,d.way,static_cast<unsigned long>(r));note(line);}
 if(d.misses>=25){
  // The driver took the effect but refuses to play it: next way.
  d.closeEffect();d.way=(d.way+1)%ways;d.misses=0;d.openAt=now+500;
  d.now.trouble=Reading::Failed;d.now.error=r;
 }else if(r==DIERR_INPUTLOST||r==DIERR_NOTACQUIRED||r==DIERR_NOTEXCLUSIVEACQUIRED||r==DIERR_NOTDOWNLOADED){
  d.closeEffect();d.openAt=now+500;
 }
}
// One base can show up twice under the same ID (Fanatec). Opening the second copy resets the
// motor of the first, so only one copy may be open: the one that steers, else the first that works.
inline bool sameKind(const Dev& a,const Dev& b){return !strncmp(a.now.key,b.now.key,9);}
inline void openMotors(Dev* list,int used,const char* steers,uint64_t now){
 for(int pass=0;pass<2;++pass)for(int i=0;i<used;++i){
  Dev& d=list[i];
  if((pass==0)!=!strcmp(d.now.key,steers)||!d.motor||d.effect||now<d.openAt)continue;
  Dev* other=nullptr;
  for(int k=0;k<used;++k)if(k!=i&&list[k].effect&&sameKind(d,list[k]))other=&list[k];
  if(other){
   if(pass||d.tries>=3){d.now.trouble=Reading::Copy;continue;}
   letGo(*other);other->openAt=now+3000;
  }
  // A copy of this mod that is still closing holds the motor for a moment.
  const HRESULT r=openMotor(d,d.window);
  if(FAILED(r))d.tries++;else d.tries=0;
  if(r!=d.last){
   char line[190];sprintf_s(line,"[RealDriversMod] Force feedback %s %s way=%d hr=%08lX%s",d.now.key,SUCCEEDED(r)?"ready":"not available",d.way,static_cast<unsigned long>(r),busy(r)?" (another program holds the motor)":"");
   note(line);d.last=r;
  }
  d.openAt=now+(d.tries<3?3000:10000);
 }
}
inline void useWay(Dev* list,int used,int way,uint64_t now){
 for(int i=0;i<used;++i){list[i].way=way;if(list[i].effect){list[i].closeEffect();list[i].openAt=now;}}
}
inline bool poll(Dev& d){
 DIJOYSTATE2 s{};
 d.dev->Poll();
 HRESULT r=d.dev->GetDeviceState(sizeof s,&s);
 if(FAILED(r)){
  d.dev->Acquire();d.dev->Poll();r=d.dev->GetDeviceState(sizeof s,&s);
  if(FAILED(r))return false;
 }
 const LONG raw[axisCount]={s.lX,s.lY,s.lZ,s.lRx,s.lRy,s.lRz,s.rglSlider[0],s.rglSlider[1]};
 for(int i=0;i<axisCount;++i)d.now.axis[i]=std::clamp(raw[i]/32767.f,-1.f,1.f);
 memset(d.now.buttons,0,sizeof d.now.buttons);
 auto press=[&](int i){d.now.buttons[i/64]|=1ull<<(i%64);};
 for(int i=0;i<128;++i)if(s.rgbButtons[i]&0x80)press(i);
 for(int h=0;h<4;++h)if(LOWORD(s.rgdwPOV[h])!=0xffff){
  const int step=int((s.rgdwPOV[h]%36000+2250)/4500)%8; // eight directions
  if(step==7||step<=1)press(128+4*h);
  if(step>=1&&step<=3)press(129+4*h);
  if(step>=3&&step<=5)press(130+4*h);
  if(step>=5)press(131+4*h);
 }
 return true;
}
struct Search {IDirectInput8W* input;Dev* list;int* used;HWND window;};
inline BOOL CALLBACK found(const DIDEVICEINSTANCEW* i,void* context){
 auto& s=*static_cast<Search*>(context);
 for(int k=0;k<*s.used;++k)if(IsEqualGUID(s.list[k].id,i->guidInstance)){s.list[k].seen=true;return DIENUM_CONTINUE;}
 if(*s.used==maxDevices)return DIENUM_STOP;
 Dev d;
 if(FAILED(s.input->CreateDevice(i->guidInstance,&d.dev,nullptr))||!d.dev)return DIENUM_CONTINUE;
 DIDEVCAPS caps{};caps.dwSize=sizeof caps;
 if(FAILED(d.dev->SetDataFormat(&c_dfDIJoystick2))||FAILED(d.dev->GetCapabilities(&caps))||
    (gamepad(d.dev)&&!(caps.dwFlags&DIDC_FORCEFEEDBACK))){
  // A Logitech wheel for the console looks like this until its software switches it over.
  static DWORD told=0;
  if(told!=i->guidProduct.Data1){
   told=i->guidProduct.Data1;char line[120];
   sprintf_s(line,"[RealDriversMod] Device %04X:%04X left to the game type=%08lX flags=%08lX",LOWORD(told),HIWORD(told),i->dwDevType,caps.dwFlags);note(line);
  }
  d.close();return DIENUM_CONTINUE;
 }
 DIPROPRANGE range{};range.diph={sizeof range,sizeof range.diph,0,DIPH_DEVICE};range.lMin=-32767;range.lMax=32767;
 d.dev->SetProperty(DIPROP_RANGE,&range.diph);
 setWord(d.dev,DIPROP_DEADZONE,0);
 Actuator motor;
 if(caps.dwFlags&DIDC_FORCEFEEDBACK)d.dev->EnumObjects(findActuator,&motor,DIDFT_AXIS);
 d.motor=motor.any;d.offset=motor.offset;d.object=motor.object;d.window=s.window;
 if(!d.motor)d.now.trouble=Reading::NoDriver;
 d.dev->SetCooperativeLevel(s.window,DISCL_NONEXCLUSIVE|DISCL_BACKGROUND);
 d.dev->Acquire();
 d.id=i->guidInstance;d.seen=true;d.way=std::clamp(order.method.load(),1,ways)-1;
 WideCharToMultiByte(CP_UTF8,0,i->tszProductName,-1,d.now.name,int(sizeof d.now.name)-1,nullptr,nullptr);
 for(int copy=1;copy<=maxDevices;++copy){
  sprintf_s(d.now.key,copy>1?"%04X:%04X#%d":"%04X:%04X",LOWORD(i->guidProduct.Data1),HIWORD(i->guidProduct.Data1),copy);
  bool taken=false;
  for(int k=0;k<*s.used;++k)taken=taken||!strcmp(s.list[k].now.key,d.now.key);
  if(!taken)break;
 }
 char line[200];_snprintf_s(line,_TRUNCATE,"[RealDriversMod] Device %s \"%s\" axes=%lu buttons=%lu motor=%d marked=%d offset=%ld object=%lX driver=%d flags=%lX type=%lX",d.now.key,d.now.name,caps.dwAxes,caps.dwButtons,int(d.motor),motor.marked,static_cast<long>(d.offset),d.object,int(!IsEqualGUID(i->guidFFDriver,GUID_NULL)),caps.dwFlags,i->dwDevType);note(line);
 s.list[(*s.used)++]=d;
 return DIENUM_CONTINUE;
}
inline void run(HMODULE self){
 using Create=HRESULT(WINAPI*)(HINSTANCE,DWORD,REFIID,void**,IUnknown*);
 // From the system folder, never a loader with the same name beside the game.
 HMODULE dll=LoadLibraryExW(L"dinput8.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 auto create=dll?reinterpret_cast<Create>(GetProcAddress(dll,"DirectInput8Create")):nullptr;
 wchar_t name[48];swprintf_s(name,L"RealDriversModWheel%p",static_cast<void*>(self));
 WNDCLASSW c{};c.lpfnWndProc=proc;c.hInstance=self;c.lpszClassName=name;
 const ATOM atom=RegisterClassW(&c);
 HWND window=atom?CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,name,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,self,nullptr):nullptr;
 IDirectInput8W* input=nullptr;
 if(!create||!window||FAILED(create(self,DIRECTINPUT_VERSION,IID_IDirectInput8W,reinterpret_cast<void**>(&input),nullptr)))input=nullptr;
 if(!input)note("[RealDriversMod] DirectInput unavailable");
 drift::Lead lead;
 HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,0x2 /* high resolution */,TIMER_ALL_ACCESS);
 if(!timer)timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
 Dev list[maxDevices];int used=0;
 Force force;Rack rack;rumble::Shaker shaker;
 uint64_t searchAt=0;
 MotorTest test;unsigned asked=order.testAsk.load();int method=-1;
 auto clock=std::chrono::steady_clock::now();
 // The map and the pause menu stop the scripts. The D-pad has to work there as well.
 while(input&&heartbeat.load()&&GetTickCount64()-heartbeat.load()<(order.hats.load()?3600000ull:10000ull)){
  MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
  const uint64_t now=GetTickCount64();
  if(GetWindowLongPtrW(window,GWLP_USERDATA)){SetWindowLongPtrW(window,GWLP_USERDATA,0);searchAt=now+800;}
  if(searchAt!=~0ull&&now>=searchAt){
   searchAt=~0ull;
   for(int i=0;i<used;++i)list[i].seen=false;
   Search s{input,list,&used,window};
   input->EnumDevices(DI8DEVCLASS_GAMECTRL,found,&s,DIEDFL_ATTACHEDONLY);
   int kept=0;
   for(int i=0;i<used;++i){
    if(list[i].seen){if(kept!=i)list[kept]=list[i];++kept;continue;}
    char line[120];sprintf_s(line,"[RealDriversMod] Device %s removed",list[i].now.key);note(line);
    list[i].close();
   }
   for(int i=kept;i<used;++i)list[i]=Dev{};
   used=kept;
  }
  char steers[24];
  AcquireSRWLockShared(&lock);strcpy_s(steers,steering.device);ReleaseSRWLockShared(&lock);
  if(const int wanted=std::clamp(order.method.load(),1,ways)-1;wanted!=method){
   method=wanted;useWay(list,used,wanted,now);
  }
  openMotors(list,used,steers,now);
  Frame next;
  for(int i=0;i<used;++i){
   Dev& d=list[i];
   if(poll(d))next.device[next.count++]=d.now;
  }
  Bind wheel;
  AcquireSRWLockExclusive(&lock);
  shared=next;wheel=steering;
  unsigned hat=order.hats.load()?hatPad::pressed(next,boundTo):0;
  ReleaseSRWLockExclusive(&lock);
  if(hat){DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);if(pid!=GetCurrentProcessId())hat=0;}
  hatPad::send(hat,now);
  const auto t=std::chrono::steady_clock::now();
  const float dt=std::chrono::duration<float>(t-clock).count();clock=t;
  const float turned=valueOf(wheel,next,true);
  if(wheel.kind==Bind::Axis&&next.find(wheel.device)){drift::liveLead=lead.step(dt,turned,order.lead.load());drift::liveTurn=turned;drift::liveTurnAt=now;}
  const bool attached=wheel.kind==Bind::Axis&&next.find(wheel.device);
  if(const unsigned a=order.testAsk.load();a!=asked){asked=a;test.begin(turned);if(!attached)test.result=MotorTest::NoMotor;}
  const bool on=!test.running()&&order.on.load()&&now-order.stamp.load()<=150&&next.find(wheel.device)&&wheel.kind==Bind::Axis;
  const Road road{order.lock.load(),order.center.load(),order.ratio.load(),order.slide.load(),order.share.load(),order.direct.load()};
  // Only one of the two pulls. The other one fades out, so a change of the model is soft.
  const bool tires=order.tires.load();
  const float pull=std::clamp(rack.step(dt,turned,drift::rackNow(now),order.strength.load(),order.caster.load(),order.damping.load(),on&&tires,road,{order.loss.load(),order.selfCenter.load()})+
   force.step(dt,turned,order.goal.load(),order.weight.load(),order.strength.load(),order.damping.load(),on&&!tires,road),-1.f,1.f);
  // The vibration of the game comes on top and only while the wheel drives.
  const float shake=order.shake.load(),pop=order.pop.load();
  const float level=std::clamp(pull+shaker.step(dt,rumble::strong.load(),rumble::light.load(),shake,order.strength.load(),pull,
   on&&(shake>0||pop>0)&&rumble::fresh(rumble::stamp.load(),now,150),pop,rumble::fresh(rumble::popAt.load(),now,rumble::popMs),rumble::jolt.load()),-1.f,1.f);
  // One base can show up twice (Fanatec). The force goes to the copy with the motor.
  Dev* motor=nullptr;
  for(int i=0;i<used;++i)if(list[i].effect&&!strncmp(list[i].now.key,wheel.device,9)&&(!motor||!strcmp(list[i].now.key,wheel.device)))motor=&list[i];
  const float push=test.step(dt,turned,motor&&attached);
  for(int i=0;i<used;++i)if(list[i].effect){
   // Positive pushes to the left, like the steering axis (LIMP MODE).
   const float sign=order.invert.load()?-1.f:1.f;
   sendForce(list[i],&list[i]==motor?sign*(test.running()?push:level):0.f,now);
  }
  motorOpen=motor!=nullptr;motorLevel=motor?level:0.f;
  if(test.next){
   test.next=false;
   const int way=((motor?motor->way:method)+1)%ways;
   char line[140];sprintf_s(line,"[RealDriversMod] Motor test: way=%d did not move the wheel, trying way=%d",motor?motor->way:-1,way);note(line);
   useWay(list,used,way,now);
  }
  if(const int state=test.result;state!=order.testState.load()){
   if(state!=MotorTest::Running){
    DWORD power=0;const HRESULT r=motor?motor->dev->GetForceFeedbackState(&power):E_FAIL;
    static const char* const names[]={"none","running","works","reversed","no movement","unclear","no motor"};
    char line[200];sprintf_s(line,"[RealDriversMod] Motor test: %s device=%s way=%d moved=%d/%d state=%08lX hr=%08lX sends=%u errors=%u",names[state],motor?motor->now.key:"-",motor?motor->way:-1,test.moved[0],test.moved[1],power,static_cast<unsigned long>(r),motorSends.load(),motorErrors.load());note(line);
    // Nothing answered: back to the chosen way. Otherwise the working way stays.
    if(state==MotorTest::Still)useWay(list,used,method,now);
    else if(motor&&(state==MotorTest::Works||state==MotorTest::Reversed)){method=motor->way;order.method=method+1;order.testMethod=method+1;}
   }
   order.testState=state;
  }
  // Without a device only a new one matters.
  LARGE_INTEGER due;due.QuadPart=used?-40000:-1000000;
  if(timer&&SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE))MsgWaitForMultipleObjects(1,&timer,FALSE,200,used?0:QS_ALLINPUT);
  else Sleep(used?4:100);
 }
 for(int i=0;i<used;++i){sendForce(list[i],0,GetTickCount64());list[i].close();}
 hatPad::send(0,GetTickCount64());
 motorOpen=false;motorLevel=0;
 if(order.testState.load()==MotorTest::Running)order.testState=MotorTest::None;
 AcquireSRWLockExclusive(&lock);shared=Frame{};ReleaseSRWLockExclusive(&lock);
 if(input)input->Release();
 if(timer)CloseHandle(timer);
 if(window)DestroyWindow(window);
 if(atom)UnregisterClassW(name,self);
 if(dll)FreeLibrary(dll);
}
inline DWORD WINAPI worker(void* module){
 try{run(static_cast<HMODULE>(module));}catch(...){}
 retryAt=GetTickCount64()+2500;
 threadState=0;
 FreeLibraryAndExitThread(static_cast<HMODULE>(module),0);
}
}
inline void start(){
 const uint64_t t=GetTickCount64();
 heartbeat=t;
 if(threadState.load()||t<retryAt.load())return;
 HMODULE self=nullptr;
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&device::worker),&self))return;
 threadState=1;
 HANDLE thread=CreateThread(nullptr,0,device::worker,self,0,nullptr);
 if(thread)CloseHandle(thread);
 else{threadState=0;retryAt=t+2500;FreeLibrary(self);}
}
// Waits briefly so that the next copy finds the motor free.
inline void stop(){
 order.on=false;heartbeat=0;
 for(int i=0;i<60&&threadState.load();++i)Sleep(10);
}
}
