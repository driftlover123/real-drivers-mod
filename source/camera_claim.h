#pragma once
#include <cstdint>
#include <cstring>
// The game keeps a list of the script threads that asked for a scripted camera
// (RENDER_SCRIPT_CAMS). It returns to its own camera only when the list is empty.
// A shop asks from another thread. If our entry stays behind, the camera hangs in
// the shop after the player has left it.
namespace claim {
constexpr uintptr_t directorRva=0x99fecf0,getRva=0x4ee7630,removeRva=0x18edda3,startRva=0x5b7ece7;
constexpr int camsAt=0x28c,listAt=0x298,countAt=0x2a0,maxThreads=16;
struct List {
 int count=-1,cams=0; // -1: not readable
 unsigned id[maxThreads]{};
 bool has(unsigned i)const{
  for(int k=0;k<count;++k)if(id[k]==i)return true;
  return false;
 }
};
inline bool layout(uintptr_t base){
 if(!base)return false;
 __try{
  return !memcmp((void*)(base+getRva),"\x48\x8b\x05\xb9\x76\xb1\x04\xc3",8)&&
   !memcmp((void*)(base+removeRva),"\x4c\x8b\x8f\x98\x02\x00\x00\x44\x0f\xb7\x97\xa0\x02\x00\x00",15)&&
   !memcmp((void*)(base+startRva),"\x83\xb9\x8c\x02\x00\x00\x00",7);
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline List readFrom(uintptr_t director){
 List l;
 __try{
  const int n=*reinterpret_cast<unsigned short*>(director+countAt);
  if(n>maxThreads)return l;
  const auto* p=*reinterpret_cast<const unsigned* const*>(director+listAt);
  if(n&&!p)return l;
  for(int i=0;i<n;++i)l.id[i]=p[i];
  l.cams=*reinterpret_cast<int*>(director+camsAt);l.count=n;
 }__except(EXCEPTION_EXECUTE_HANDLER){l.count=-1;}
 return l;
}
inline List read(uintptr_t base){
 static uintptr_t checked=0;static bool good=false;
 if(checked!=base){checked=base;good=layout(base);}
 if(!good)return {};
 uintptr_t director=0;
 __try{director=*reinterpret_cast<uintptr_t*>(base+directorRva);}__except(EXCEPTION_EXECUTE_HANDLER){}
 return director>=65536&&director<0x800000000000ULL&&!(director&7)?readFrom(director):List{};
}
struct Claim {
 bool held=false;
 unsigned mine=0; // our thread, 0 when it had an entry before we asked
 void taken(const List& before,const List& after){
  held=true;mine=0;
  if(before.count<0)return;
  for(int i=0;i<after.count;++i)if(!before.has(after.id[i]))mine=after.id[i];
 }
 // Looks whether our entry is gone.
 void check(const List& l){if(!l.count||(l.count>0&&mine&&!l.has(mine)))held=false;}
 // May our entry go while something else is on screen? Yes when another thread asks
 // too. An entry alone can be shared with a camera of the game in the same thread,
 // so it goes only when no scripted camera is left or the player walks around freely.
 bool drop(const List& l,bool walking)const{
  if(!held||l.count<1)return false;
  if(mine&&l.count>1)return true;
  return l.count==1&&(!l.cams||walking);
 }
};
}
