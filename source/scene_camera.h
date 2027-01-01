#pragma once
#include <cstdint>
#include <cstring>
// The game picks the picture from a list of camera directors, a later one hides an earlier
// one. The first director for animated scenes sits before the scripted cameras. Our chase
// cam therefore covers such a scene, and nothing on screen tells that one is running.
namespace sceneCam {
// anim_scene_director and the two other directors of the same type.
constexpr uintptr_t slotRva[3]={0x98c14b0,0x98c14b8,0x98c14c0},createCode[3]={0x57156f1,0x571574b,0x5715769},weightCode=0x5406d30;
constexpr int stateAt=0x258,mutedAt=0x25e;
// 0 fades in, 1 is fully on, 2 fades out, 3 is off.
inline bool runningAt(uintptr_t director){
 __try{
  if(*reinterpret_cast<const unsigned char*>(director+mutedAt))return false;
  const unsigned s=*reinterpret_cast<const unsigned*>(director+stateAt);
  return s<=1;
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool layout(uintptr_t base){
 if(!base)return false;
 __try{
  for(int i=0;i<3;++i){
   if(memcmp((void*)(base+createCode[i]),"\x48\x8d\x0d",3))return false;
   if(createCode[i]+7+intptr_t(*reinterpret_cast<const int*>(base+createCode[i]+3))!=slotRva[i])return false;
  }
  return !memcmp((void*)(base+weightCode),"\x80\xb9\x5e\x02\x00\x00\x00\xb8\x03\x00\x00\x00\x75\x06\x8b\x81\x58\x02\x00\x00",20);
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// One bit for each director with a running scene.
inline unsigned readFrom(uintptr_t base){
 unsigned on=0;
 for(int i=0;i<3;++i){
  uintptr_t d=0;
  __try{d=*reinterpret_cast<const uintptr_t*>(base+slotRva[i]);}__except(EXCEPTION_EXECUTE_HANDLER){}
  if(d>=65536&&d<0x800000000000ULL&&!(d&7)&&runningAt(d))on|=1u<<i;
 }
 return on;
}
inline unsigned read(uintptr_t base){
 static uintptr_t checked=0;static bool good=false;
 if(checked!=base){checked=base;good=layout(base);}
 return good?readFrom(base):0;
}
}
