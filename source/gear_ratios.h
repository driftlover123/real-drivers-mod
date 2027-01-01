#pragma once
#include <cmath>
#include <cstdint>
// Single gear ratios of one gearbox. The list behind +0x28 belongs to one car, not to its
// model, and the game reads it in every physics step (0x519a569), also for its automatic.
namespace gearSet {
constexpr int most=10,slots=most+1; // slot 0 is reverse, slot n is gear n
constexpr int limit=16;             // gears of one gearbox
inline bool sane(float v){return std::isfinite(v)&&std::fabs(v)>.01f&&std::fabs(v)<100.f;}
struct Layout {
 int count=0,first=0,reverse=-1;
 int forward()const{return count-first;}
 int slot(int i)const{return i==reverse?0:i>=first&&i-first<most?i-first+1:-1;}
};
inline float scaled(const Layout& l,const float* stock,const int* percent,int i){
 const int s=l.slot(i);
 return s<0||percent[s]==100?stock[i]:stock[i]*percent[s]*.01f;
}
// Every gear has to stay shorter than the next one, otherwise the automatic gets lost.
// Returns the first gear that breaks this, 0 when all is well. Original pairs always pass.
inline int crossed(const Layout& l,const float* stock,const int* percent){
 for(int i=l.first;i+1<l.count;++i){
  const int a=l.slot(i),b=l.slot(i+1);
  if((a<0||percent[a]==100)&&(b<0||percent[b]==100))continue;
  if(!(scaled(l,stock,percent,i)>scaled(l,stock,percent,i+1)*1.01f))return i-l.first+1;
 }
 return 0;
}
struct Set {
 uintptr_t box=0,list=0;
 uint64_t carA=0,carB=0;
 Layout shape;
 float stock[limit]{},written[limit]{};
 // The caller made sure that t is the live gearbox of car a,b with this list.
 bool step(uintptr_t t,uintptr_t ratios,uint64_t a,uint64_t b,const Layout& l,const int* percent){
  if(l.count<1||l.count>limit||l.first<0||l.first>=l.count||l.reverse>=l.first)return false;
  auto now=reinterpret_cast<float*>(ratios);
  for(int i=0;i<l.count;++i)if(!sane(now[i]))return false;
  const bool same=a==carA&&b==carB,fresh=t!=box||ratios!=list||!same||l.count!=shape.count||l.first!=shape.first;
  for(int i=0;i<l.count;++i){
   const float v=now[i];
   // The game may copy a gearbox together with our values. Never build on those.
   if(fresh){if(!(same&&written[i]!=stock[i]&&std::fabs(v-written[i])<std::fabs(written[i])*.0001f))stock[i]=v;}
   else if(v!=written[i])stock[i]=v; // the game set it again, for example after new parts
  }
  box=t;list=ratios;carA=a;carB=b;shape=l;
  // Saved values that do not fit to a new gearbox wait until they do.
  const bool fits=!crossed(l,stock,percent);
  for(int i=0;i<l.count;++i){
   written[i]=fits?scaled(l,stock,percent,i):stock[i];
   if(now[i]!=written[i])now[i]=written[i];
  }
  return true;
 }
 // live: gearbox and list still exist. A value that the game set meanwhile stays.
 void back(bool live){
  if(live&&list){
   auto now=reinterpret_cast<float*>(list);
   for(int i=0;i<shape.count;++i)if(written[i]!=stock[i]&&now[i]==written[i])now[i]=stock[i];
  }
  *this={};
 }
};
// km/h at an engine speed in rad/s
inline float kmh(float engine,float ratio,float final,float radius){
 const float all=std::fabs(ratio*final);
 return all>.0001f?engine/all*radius*3.6f:0.f;
}
// What the menu shows of the driven car. forward is 0 without a usable gearbox.
struct View {
 int forward=0,gear=0;
 bool reverse=false;
 float stock[slots]{},now[slots]{},finalStock=0,finalNow=0;
 float top=0,engine=0,radius=0,speed=0; // rad/s, metres, km/h
 bool chart()const{return forward>0&&top>100&&top<2700&&radius>.05f&&radius<4&&finalNow>0&&finalStock>0;}
};
// A held key repeats, but only when it was pressed on the row itself.
struct Hold {
 int dir=0;
 uint64_t next=0;
 int step(uint64_t now,int tapped,int held){
  if(tapped){dir=tapped;next=now+400;return 0;}
  if(!dir||held!=dir){dir=0;return 0;}
  if(now<next)return 0;
  next=now+50;return dir;
 }
};
}
