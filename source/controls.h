// Reuse the Kerosene 0.12.x / 0.14.5 GameInput filter. See src/pads.cpp
// (Kerosene contributors, MIT). Without Kerosene own_filter.h puts the same one in.
#pragma once
#include "own_filter.h"
#include "hat_pad.h"
namespace controls {
struct Tap {
 bool down=false,armed=false;
 ULONGLONG start=0;
 bool update(bool pressed,bool enabled,ULONGLONG now){
  if(pressed&&!down){start=now;armed=enabled;}
  if(!enabled||now-start>330)armed=false;
  bool fire=armed&&down&&!pressed;
  down=pressed;
  if(!pressed)armed=false;
  return fire;
 }
};
constexpr U padX=0x10,dpad=0x3c0,padDown=0x80;
U mask(bool menu,bool manual,bool driving,bool longPress){
 U manualButtons=binds::game(binds::PadDown)|binds::game(binds::PadUp)|binds::game(binds::PadClutch);
 // D-pad Down keeps its own function in the game, the short stats display and shop menus. It
 // never gets in the way of the tap. Another button for the tap is still kept from the game.
 const U tapped=binds::game(binds::PadToggle);
 U blocked=menu?(dpad|0x4u|0x8u):(driving&&!longPress&&tapped!=padDown?tapped:0);
 if(menu&&binds::capture>=0)for(auto p:binds::pads)blocked|=p.game;
 return blocked|(manual?manualButtons:0);
}
struct Filter {
 void* original;
 volatile ULONGLONG until;
 void* clock;
 volatile U keep;
 U magic;
};
static_assert(offsetof(Filter,keep)==24);
Filter* filter=nullptr;
ULONGLONG lastUntil=0,nextTry=0;
U lastKeep=~0u;
// The function table of a reading, as the launcher hands it to the game.
void** readingTable(bool keyboard){
 if(getGameVersion()!=1794606036U)return nullptr;
 auto base=static_cast<BYTE*>(getGameBase());
 if(!base)return nullptr;
 using Create=HRESULT(WINAPI*)(void**);
 using Current=HRESULT(WINAPI*)(void*,U,void*,void**);
 using Release=ULONG(WINAPI*)(void*);
 __try{
  auto desc=reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base+0x6791dd4);
  if(desc->Name!=0x6798b45||desc->FirstThunk!=0x6793f10||
     _stricmp(reinterpret_cast<char*>(base+desc->Name),"GameInput.dll"))return nullptr;
  auto create=*reinterpret_cast<Create*>(base+desc->FirstThunk);
  if(!create||(uintptr_t(create)>>63))return nullptr;
  void *input=nullptr,*reading=nullptr;
  if(FAILED(create(&input))||!input)return nullptr;
  auto table=*static_cast<void***>(input);
  auto hr=reinterpret_cast<Current>(table[4])(input,keyboard?0x10:0x40000,nullptr,&reading);
  reinterpret_cast<Release>(table[2])(input);
  if(FAILED(hr)||!reading)return nullptr;
  auto rt=*static_cast<void***>(reading);
  reinterpret_cast<Release>(rt[2])(reading);
  return rt;
 }__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
BYTE* reader(bool keyboard){
 auto table=readingTable(keyboard);
 return table?static_cast<BYTE*>(table[keyboard?15:22]):nullptr;
}
bool ownPad(){
 if(!ownFilter::needed())return false;
 auto table=readingTable(false);
 return table&&ownFilter::putPad(&table[22]);
}
// Some launchers have the keyboard reading only after a while, so it is asked for again.
bool readingDone=false;
bool ownKeys(){
 if(!ownFilter::needed())return false;
 auto table=readingTable(true);
 readingDone=table&&ownFilter::putReading(table);
 int launcher=ownFilter::putLauncher();
 static int logged=-1;
 if(int state=launcher*2+readingDone;state!=logged){
  logged=state;
  char line[120];sprintf_s(line,"[RealDriversMod] Own key filter: game reading %d, launcher functions %d",readingDone,launcher);
  logLine(line);
 }
 return readingDone||launcher>0;
}
Filter* decodePad(const BYTE* code){
 // Kerosene pads.cpp kStubImm / kStubOldImm. All references must agree.
 if(!code||code[9]!=0x49||code[10]!=0xba||code[26]!=0x74)return nullptr;
 bool modern=code[27]==3&&code[31]==0x0f&&code[32]==0x84;
 if(!modern&&(code[27]!=0x6e||code[32]!=0x69))return nullptr;
 int off=modern?39:35;
 if(code[off-2]!=0x49||code[off-1]!=0xba||code[off+12]!=0x49||code[off+13]!=0xba)return nullptr;
 Filter *a,*b,*c;
 memcpy(&a,code+11,8);memcpy(&b,code+off,8);memcpy(&c,code+off+14,8);
 return a&&a==b&&a==c?a:nullptr;
}
Filter* lookup(){
 __try{
  BYTE* code=reader(false);
  auto a=decodePad(code);
  if(!a||a->magic!=0x4e53524b||!a->original)return nullptr;
  MEMORY_BASIC_INFORMATION info{};
  if(!VirtualQuery(a,&info,sizeof info)||info.Protect!=PAGE_READWRITE)return nullptr;
  return a;
 }__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
bool connect(){
 auto now=GetTickCount64();
 if(!filter&&now>=nextTry){
  nextTry=now+2000;
  filter=lookup();
  bool own=!filter&&ownPad()&&(filter=lookup())!=nullptr;
  static bool warned=false;
  if(filter)logLine(own?"[RealDriversMod] Own GameInput filter connected":"[RealDriversMod] GameInput filter connected");
  else if(!warned){logLine("[RealDriversMod] GameInput filter unavailable");warned=true;}
 }
 return filter!=nullptr;
}
// The D-pad of the wheel goes in below this filter.
void connectHats(){
 if(hatPad::pad.load()||!connect())return;
 static ULONGLONG again=0;const auto now=GetTickCount64();
 if(now<again)return;
 again=now+5000;
 __try{
  logLine(hatPad::attach(&filter->original)?"[RealDriversMod] D-pad of the wheel connected":"[RealDriversMod] D-pad of the wheel unavailable");
 }__except(EXCEPTION_EXECUTE_HANDLER){logLine("[RealDriversMod] D-pad of the wheel failed");}
}
bool set(U hide){
 auto now=GetTickCount64();
 if(hide)connect();
 if(!filter)return !hide;
 __try{
  if(filter->magic!=0x4e53524b){filter=nullptr;return false;}
  // Respect another menu's live reservation, never extend it.
  if(filter->until>now&&(filter->until!=lastUntil||filter->keep!=lastKeep)){
   return (filter->keep&hide)==0;
  }
  if(!hide){
   if(lastUntil&&filter->until==lastUntil&&filter->keep==lastKeep)filter->until=0;
   lastUntil=0;return true;
  }
  lastKeep=~hide;lastUntil=now+110;
  filter->keep=lastKeep;filter->until=lastUntil;
  return true;
 }__except(EXCEPTION_EXECUTE_HANDLER){filter=nullptr;return false;}
}

struct Keys {U magic,reserved;volatile ULONGLONG until;BYTE bits[32];};
struct KeyData {void* orig; Keys* keys;void* clock;U magic,kind;};
static_assert(sizeof(Keys)==sizeof(ownFilter::Block)&&offsetof(Keys,bits)==offsetof(ownFilter::Block,bits));
Keys* kb=nullptr;
ULONGLONG kbUntil=0,kbTry=0;
Keys* lookupKeys(){
 __try{
  BYTE* code=reader(true);
  if(!code)return nullptr;
  KeyData *a,*b,*c,*d;
  memcpy(&a,code+27,8);memcpy(&b,code+41,8);
  memcpy(&c,code+119,8);memcpy(&d,code+193,8);
  if(!a||a!=b||a!=c||a!=d||a->magic!=0x444b4b52||a->kind!=3)return nullptr;
  auto k=a->keys;
  if(!k||k->magic!=0x424b4b52)return nullptr;
  MEMORY_BASIC_INFORMATION info{};
  if(!VirtualQuery(k,&info,sizeof info)||info.Protect!=PAGE_READWRITE)return nullptr;
  return k;
 }__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
void keyBits(BYTE* bits,bool menu,bool driving,bool seated){
 memset(bits,0,32);
 auto add=[&](int k){
  if(!k)return;
  bits[k/8]|=BYTE(1u<<(k%8));
  if(k==VK_CONTROL||k==VK_SHIFT)for(int side:{0,1}){
   int v=(k==VK_CONTROL?VK_LCONTROL:VK_LSHIFT)+side;bits[v/8]|=BYTE(1u<<(v%8));
  }
 };
 if(menu)for(int k:{VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_NUMPAD2,VK_NUMPAD4,VK_NUMPAD6,VK_NUMPAD8,VK_BACK,VK_RETURN,int('R'),VK_DELETE,binds::key(binds::Menu)})add(k);
 if(menu&&binds::capture>=0)for(int k=1;k<256;k++)if(binds::supported(binds::Menu,k))add(k);
 if(seated)add(binds::key(binds::Toggle));
 if(driving)for(auto k:{binds::Down,binds::Up,binds::Clutch,binds::PageDown,binds::PageUp,binds::NumDown,binds::NumUp})add(binds::key(k));
}
bool keyboard(bool menu,bool driving,bool seated=false){
 auto now=GetTickCount64();
 if(!kb&&(menu||driving||seated)&&now>=kbTry){
  kbTry=now+2000;kb=lookupKeys();
  if(!kb&&ownKeys())kb=reinterpret_cast<Keys*>(ownFilter::block);
  logLine(kb?"[RealDriversMod] Key filter connected":"[RealDriversMod] Key filter unavailable");
 }
 if(!kb)return false;
 if(!readingDone&&kb==reinterpret_cast<Keys*>(ownFilter::block)&&(menu||driving||seated)&&now>=kbTry){kbTry=now+3000;ownKeys();}
 __try{
  if(kb->magic!=0x424b4b52){kb=nullptr;return false;}
  if(kb->until>now&&kb->until!=kbUntil)return false;
  if(!menu&&!driving&&!seated){
   if(kbUntil&&kb->until==kbUntil)kb->until=0;
   kbUntil=0;return true;
  }
  BYTE bits[32];keyBits(bits,menu,driving,seated);
  if(memcmp(bits,kb->bits,32))memcpy(kb->bits,bits,32);
  kbUntil=now+110;kb->until=kbUntil;return true;
 }__except(EXCEPTION_EXECUTE_HANDLER){kb=nullptr;return false;}
}
}
