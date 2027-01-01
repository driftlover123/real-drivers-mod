#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
// Automatic with drift physics: one or two gears above the game's own choice.
// The game's gearbox update (0x5199C60) picks the next gear from the current gear
// and the engine side speeds. Around that update the box shows the stock gear and
// the speeds that gear would have. The decision stays entirely the game's, only
// its result moves up. Gear changes themselves run in the game unmodified.
namespace gearUp {
using P=uintptr_t;
constexpr int entryRva=0x5199c60,exitRva=0x519a58f;
constexpr int nowGear=0xc4,nextGear=0xcc,countAt=0xd4,reverseAt=0xe4,firstAt=0xe8,
              ratiosAt=0x28,finalAt=0x78,effectiveAt=0x84;
inline std::atomic<P> box{0};
inline std::atomic<uint64_t> until{0};
inline std::atomic<bool> ready{false};
inline std::atomic<int> offset{1}; // gears above the choice of the game
inline std::atomic<int> stockGear{0},actualGear{0};
inline std::atomic<unsigned> updates{0};
template<class T> inline T& at(P p,int o){return *reinterpret_cast<T*>(p+o);}
// Outlives single missed script ticks, ends soon after the last request.
inline void request(P t,uint64_t now,int gears=1){offset=gears;until=now+300;box=t;}
inline void clear(){box=0;}
// by is the offset that led to the present gear. The player can change it at any time.
struct State {P box=0;int stock=0,actual=0,by=1;bool inside=false;};
inline State state;
inline int raised(int gear,int first,int gears,int by){
 return gear<first||gear>=gears?gear:gear+by<gears?gear+by:gears-1;
}
inline int logical(int gear,int first){return gear<first?-1:gear-first+1;}
// engine and the two wheel side speeds are the caller's stack arguments.
inline void enter(P t,uint64_t now,float& engine,float& wheels,float& body){
 if(!t||t!=box.load())return;
 if(now>until.load()){state={};return;}
 int gears=at<int>(t,countAt),first=at<int>(t,firstAt),actual=at<int>(t,nowGear);
 P ratios=at<P>(t,ratiosAt);
 if(gears<2||gears>16||first<0||first>=gears||actual<0||actual>=gears||!ratios)return;
 // The game finishes a running gear change on its own.
 if(actual!=at<int>(t,nextGear))return;
 // An unexpected gear was set by the game directly, so it is a stock gear.
 if(state.box!=t||raised(state.stock,first,gears,state.by)!=actual){state={};state.box=t;state.stock=actual;}
 int stock=state.stock;
 float scale=1;
 if(stock!=actual){
  float a=at<float>(ratios,4*actual),s=at<float>(ratios,4*stock);
  scale=a!=0?std::fabs(s/a):0;
  if(!(scale>.05f&&scale<20.f)){state={};return;}
 }
 state.actual=actual;state.inside=true;
 at<int>(t,nowGear)=at<int>(t,nextGear)=stock;
 engine*=scale;wheels*=scale;body*=scale;
}
inline void leave(P t){
 if(!state.inside||t!=state.box)return;
 state.inside=false;
 int gears=at<int>(t,countAt),first=at<int>(t,firstAt);
 int now=at<int>(t,nowGear),next=at<int>(t,nextGear);
 if(next<0||next>=gears)next=state.stock;
 const int by=offset;
 int target=raised(next,first,gears,by);
 // A direct gear change inside the update takes effect at once, as in the game.
 int current=now!=state.stock?target:state.actual;
 at<int>(t,nowGear)=current;at<int>(t,nextGear)=target;
 at<float>(t,effectiveAt)=at<float>(at<P>(t,ratiosAt),4*current)*at<float>(t,finalAt);
 state.stock=next;state.by=by;
 stockGear=logical(next,first);actualGear=logical(target,first);
 updates.fetch_add(1,std::memory_order_relaxed);
}
inline bool layout(P base){
 return !memcmp((void*)(base+entryRva),"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x81\xec\x58\x01\x00\x00",19)
  &&!memcmp((void*)(base+0x5198b48),"\xc5\x78\x29\xc1\xc5\x7a\x11\x5c\x24\x68\xc5\xfa\x11\x74\x24\x60",16)
  &&!memcmp((void*)(base+0x5198b64),"\xc5\xfa\x11\x44\x24\x40\xc5\x7a\x11\x64\x24\x30\x88\x44\x24\x28\xc5\xfa\x11\x6c\x24\x20\xc5\xfa\x11\x64\x24\x38\xe8\x6b\x0d\x00\x00",33)
  &&!memcmp((void*)(base+0x519a563),"\x89\x96\xcc\x00\x00\x00\x48\x8b\x46\x28",10)
  &&!memcmp((void*)(base+0x519a587),"\xc5\xfa\x11\x86\x84\x00\x00\x00\xc5\xf8\x28\xb4\x24\xb0\x00\x00\x00",17);
}
}
