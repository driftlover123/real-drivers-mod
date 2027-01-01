#pragma once
#include <cmath>
#include <cstdint>
// Final drive of one gearbox. The game multiplies every gear ratio with the value at
// +0x78 of the gearbox in each physics step (0x519a582), and its automatic uses the
// same value for its shift points. Writing this one field is therefore enough.
// The field belongs to one car, not to its model.
namespace finalGear {
constexpr int valueAt=0x78;
inline bool sane(float v){return std::isfinite(v)&&v>.0001f&&v<200.f;}
struct Drive {
 uintptr_t box=0;
 uint64_t carA=0,carB=0;
 float stock=0,written=0;
 static float& field(uintptr_t t){return *reinterpret_cast<float*>(t+valueAt);}
 // The caller made sure that t is the live gearbox of car a,b.
 // Returns false when the gearbox has no usable value.
 bool step(uintptr_t t,uint64_t a,uint64_t b,int percent){
  const float now=field(t);
  if(!sane(now))return false;
  const bool same=a==carA&&b==carB;
  if(t!=box||!same){
   // The game may copy a gearbox together with our value. Never build on that one.
   if(!(same&&written!=stock&&std::fabs(now-written)<written*.0001f))stock=now;
   box=t;carA=a;carB=b;
  }else if(now!=written)stock=now; // the game set it again, for example after new parts
  written=percent==100?stock:stock*percent*.01f;
  if(now!=written)field(t)=written;
  return true;
 }
 // live: the gearbox still exists. A value that the game set meanwhile stays.
 void back(bool live){
  if(live&&box&&written!=stock&&field(box)==written)field(box)=stock;
  *this={};
 }
};
}
