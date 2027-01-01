#pragma once
// The game must not see the buttons and keys this mod uses. With Kerosene its
// filters do that (see controls.h). Without Kerosene the same filters are put in
// here, byte for byte, so a Kerosene that is loaded later takes them over.
// Their memory is never freed and holds no pointer into this mod: after an unload
// the filters let everything through again by themselves.
#include "input_stubs.h"
#include <psapi.h>
namespace ownFilter {
struct Pad {
 void* original;volatile ULONGLONG until;void* clock;uint32_t keep,magic;
 volatile ULONGLONG injectUntil;float injectLeft,injectRight;
 volatile ULONGLONG zeroUntil,zeroRightUntil;
 volatile uint32_t guard,orBits;volatile ULONGLONG orUntil,guardUntil;
};
static_assert(sizeof(Pad)==88&&offsetof(Pad,keep)==24&&offsetof(Pad,injectUntil)==32&&offsetof(Pad,zeroUntil)==48&&
 offsetof(Pad,guard)==64&&offsetof(Pad,orUntil)==72&&offsetof(Pad,guardUntil)==80);
struct Block {uint32_t magic,unused;volatile ULONGLONG until;BYTE bits[32];};
struct Key {void* original;Block* block;void* clock;uint32_t magic,kind;void* original2;};
static_assert(offsetof(Block,bits)==16&&offsetof(Key,magic)==24&&offsetof(Key,original2)==32);
constexpr uint32_t padMagic=0x4e53524b,blockMagic=0x424b4b52,keyMagic=0x444b4b52;
enum Kind {Poll,Board,Raw,ReadingState,ReadingCount};
struct Code {const unsigned char* bytes;size_t size;size_t at[4];int count;};
inline constexpr Code padCode{stubs::pad,sizeof stubs::pad,{11,39,53},3};
inline constexpr Code keyCodes[]={
 {stubs::keyPoll,sizeof stubs::keyPoll,{10,33,47},3},{stubs::keyBoard,sizeof stubs::keyBoard,{11,35,49},3},
 {stubs::keyRaw,sizeof stubs::keyRaw,{24,75,89},3},{stubs::readingState,sizeof stubs::readingState,{27,41,119,193},4},
 {stubs::readingCount,sizeof stubs::readingCount,{17,31,101,137},4}};
inline Block* block=nullptr;

inline bool readable(const void* p,size_t n){
 MEMORY_BASIC_INFORMATION m{};
 if(!p||!VirtualQuery(p,&m,sizeof m)||m.State!=MEM_COMMIT||(m.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return false;
 return static_cast<const BYTE*>(p)+n<=static_cast<const BYTE*>(m.BaseAddress)+m.RegionSize;
}
inline bool executable(const void* p){
 MEMORY_BASIC_INFORMATION m{};
 return p&&VirtualQuery(p,&m,sizeof m)&&m.State==MEM_COMMIT&&
  (m.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))!=0;
}
// The data of a filter that is already there, from Kerosene or from this mod before a reload.
inline void* dataOf(const void* code,const Code& c){
 if(!readable(code,c.size))return nullptr;
 auto p=static_cast<const BYTE*>(code);
 for(size_t i=0;i<c.size;++i){
  bool address=false;
  for(int k=0;k<c.count;++k)address=address||(i>=c.at[k]&&i<c.at[k]+8);
  if(!address&&p[i]!=c.bytes[i])return nullptr;
 }
 void* d;memcpy(&d,p+c.at[0],8);return d;
}
inline Key* keyAt(const void* code){
 for(auto& c:keyCodes){
  auto d=static_cast<Key*>(dataOf(code,c));
  if(d&&readable(d,sizeof *d)&&d->magic==keyMagic&&readable(d->block,sizeof(Block))&&d->block->magic==blockMagic)return d;
 }
 return nullptr;
}
inline void* memory(size_t size){return VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);}
inline void* clock(){return reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetTickCount64"));}
inline void* build(const Code& c,void* data){
 auto code=static_cast<BYTE*>(memory(c.size));
 if(!code)return nullptr;
 memcpy(code,c.bytes,c.size);
 for(int k=0;k<c.count;++k)memcpy(code+c.at[k],&data,8);
 DWORD old=0;
 if(!VirtualProtect(code,c.size,PAGE_EXECUTE_READ,&old)){VirtualFree(code,0,MEM_RELEASE);return nullptr;}
 FlushInstructionCache(GetCurrentProcess(),code,c.size);
 return code;
}
inline bool write(void** slot,void* value){
 DWORD old=0;
 if(!VirtualProtect(slot,8,PAGE_READWRITE,&old))return false;
 InterlockedExchangePointer(slot,value);
 VirtualProtect(slot,8,old,&old);
 return true;
}
// IGameInputReading::GetGamepadState.
inline bool putPad(void** slot){
 if(!readable(slot,8)||!executable(*slot))return false;
 if(dataOf(*slot,padCode))return true;
 auto d=static_cast<Pad*>(memory(sizeof(Pad)));
 if(!d)return false;
 d->original=*slot;d->clock=clock();d->keep=d->guard=~0u;d->magic=padMagic;
 void* code=d->clock?build(padCode,d):nullptr;
 return code&&write(slot,code);
}
inline bool putKey(void** slot,Kind kind,void* original2=nullptr){
 if(!readable(slot,8)||!executable(*slot))return false;
 if(auto k=keyAt(*slot)){if(!block)block=k->block;return true;}
 if(!block){
  block=static_cast<Block*>(memory(sizeof(Block)));
  if(!block)return false;
  block->magic=blockMagic;
 }
 auto d=static_cast<Key*>(memory(sizeof(Key)));
 if(!d)return false;
 *d={*slot,block,clock(),keyMagic,uint32_t(kind),original2};
 void* code=d->clock?build(keyCodes[kind],d):nullptr;
 return code&&write(slot,code);
}
// The table of a keyboard reading: GetKeyCount is entry 14, GetKeyState entry 15.
inline bool putReading(void** table){
 if(!readable(table+14,16))return false;
 void* state=table[15];
 if(auto k=keyAt(state))state=k->original;
 return putKey(&table[15],ReadingState)&&putKey(&table[14],ReadingCount,state);
}
// Keyboard functions that one module takes from user32.dll. Returns how many it has.
inline int putImports(BYTE* base){
 int found=0;
 __try{
  auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);
  if(!readable(base,sizeof *dos)||dos->e_magic!=IMAGE_DOS_SIGNATURE)return 0;
  auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
  if(nt->Signature!=IMAGE_NT_SIGNATURE)return 0;
  const DWORD size=nt->OptionalHeader.SizeOfImage,dir=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
  if(!dir||dir>=size)return 0;
  auto d=reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base+dir);
  for(int n=0;d->Name&&d->Name<size&&n<512;++d,++n){
   if(!d->OriginalFirstThunk||!d->FirstThunk||d->OriginalFirstThunk>=size||d->FirstThunk>=size)continue;
   auto names=reinterpret_cast<IMAGE_THUNK_DATA64*>(base+d->OriginalFirstThunk);
   auto slots=reinterpret_cast<void**>(base+d->FirstThunk);
   for(int i=0;names[i].u1.AddressOfData;++i){
    if(IMAGE_SNAP_BY_ORDINAL64(names[i].u1.Ordinal)||names[i].u1.AddressOfData>=size)continue;
    auto name=reinterpret_cast<char*>(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base+names[i].u1.AddressOfData)->Name);
    int kind=!strcmp(name,"GetAsyncKeyState")||!strcmp(name,"GetKeyState")?Poll:!strcmp(name,"GetKeyboardState")?Board:!strcmp(name,"GetRawInputData")?Raw:-1;
    if(kind>=0&&putKey(slots+i,Kind(kind)))++found;
   }
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){}
 return found;
}
// Only the launcher itself and libraries beside it. Never ViceHook or a plugin,
// they have to keep seeing the keys.
inline bool launcherPart(const wchar_t* exe,const wchar_t* file){
 auto a=wcsrchr(exe,L'\\'),b=wcsrchr(file,L'\\');
 if(!a||!b||a-exe!=b-file||_wcsnicmp(exe,file,size_t(a-exe)))return false;
 auto dot=wcsrchr(b,L'.');
 return _wcsicmp(b+1,L"ViceHook.dll")&&!(dot&&!_wcsicmp(dot,L".asi"));
}
inline int putLauncher(){
 wchar_t exe[1024]{};
 DWORD n=GetModuleFileNameW(nullptr,exe,1024);
 if(!n||n>=1024)return 0;
 HMODULE list[512];DWORD bytes=0;int found=0;
 if(!K32EnumProcessModules(GetCurrentProcess(),list,sizeof list,&bytes))return putImports(reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr)));
 for(DWORD i=0;i<std::min<DWORD>(bytes/sizeof(HMODULE),512);++i){
  wchar_t file[1024]{};n=GetModuleFileNameW(list[i],file,1024);
  if(n&&n<1024&&launcherPart(exe,file))found+=putImports(reinterpret_cast<BYTE*>(list[i]));
 }
 return found;
}
// A player who has Kerosene also has its settings, also the one that turns the filters off.
inline bool needed(){return !GetModuleHandleW(L"Kerosene.asi");}
}
