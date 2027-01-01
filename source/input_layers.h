#pragma once
#include <cstdint>
#include <cstring>
// The game stacks named layers for its controls. While driving and walking only "main" is
// active. The menu of the tuning shop adds its own layer, also when the shop uses neither a
// scripted camera nor a frozen vehicle, as seen with a motorcycle.
namespace layers {
constexpr uintptr_t tableRva=0xab778d0,countCode=0x50ea3de,topCode=0x50ea428;
constexpr int recordsAt=0xf48,recordSize=0x60,nameAt=0x44,slotCountAt=0x274c,tableSize=0x2a48,maxSlots=64,maxActive=8;
constexpr unsigned mainLayer=0x27EB33D7u,shopLayer=0xDC8AB4DFu,sceneLayer=0xD454DC2Bu; // the last one is "cutscene"
struct Active {
 int count=-1; // -1: not readable
 unsigned name[maxActive]{};
 bool has(unsigned n)const{
  for(int i=0;i<count;++i)if(name[i]==n)return true;
  return false;
 }
 bool operator==(const Active& o)const{return count==o.count&&!memcmp(name,o.name,sizeof name);}
};
inline bool layout(uintptr_t base){
 if(!base)return false;
 __try{
  return !memcmp((void*)(base+countCode),"\x8b\x05\x38\xfc\xa8\x05\xff\xc8",8)&&
   !memcmp((void*)(base+topCode),"\x83\x3d\xe1\xfe\xa8\x05\xff",7);
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline Active readFrom(uintptr_t table){
 Active a;
 __try{
  const int slots=*reinterpret_cast<const int*>(table+slotCountAt);
  if(slots<1||slots>maxSlots)return a;
  int n=0;
  for(int i=0;i<slots&&n<maxActive;++i){
   const uintptr_t r=table+recordsAt+uintptr_t(i)*recordSize;
   if(*reinterpret_cast<const unsigned short*>(r)!=0xffff)a.name[n++]=*reinterpret_cast<const unsigned*>(r+nameAt);
  }
  a.count=n;
 }__except(EXCEPTION_EXECUTE_HANDLER){a=Active{};}
 return a;
}
inline Active read(uintptr_t base){
 static uintptr_t checked=0;static bool good=false;
 if(checked!=base){checked=base;good=layout(base);}
 return good?readFrom(base+tableRva):Active{};
}
}
