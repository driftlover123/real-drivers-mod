#pragma once
#include "wheel_logic.h"
#include "own_filter.h"
// The D-pad of a wheel as the D-pad of the controller. The game asks the launcher for the
// buttons of the controller. A second filter below the one of controls.h adds the directions
// to the answer. So the filters above still keep them from the game while a menu is open.
// The filter is the same code as in own_filter.h, its memory is never freed, and without
// fresh orders it lets everything through.
namespace hatPad {
constexpr int firstHat=128; // the first hat of a device, see poll() in wheel_device.h
constexpr uint64_t hatBits=0xF; // bits 128 to 131 are bits 0 to 3 of the third word
inline std::atomic<ownFilter::Pad*> pad{nullptr};
// Up, right, down, left to the bits of XInput and of GameInput.
constexpr uint32_t xinput(unsigned hat){return (hat&1?1u:0u)|(hat&2?8u:0u)|(hat&4?2u:0u)|(hat&8?4u:0u);}
constexpr uint32_t game(unsigned hat){return (hat&1?0x40u:0u)|(hat&2?0x200u:0u)|(hat&4?0x80u:0u)|(hat&8?0x100u:0u);}
// Only devices with a binding count. A controller that also shows up here keeps its own way.
struct Keys {int count=0;char key[wheelIn::Items][24]{};
 bool has(const char* k)const{for(int i=0;i<count;++i)if(!strcmp(key[i],k))return true;return false;}
};
inline Keys keysOf(const wheelIn::Bind* binds){
 Keys k;
 for(int i=0;i<wheelIn::Items;++i)if(binds[i].kind&&!k.has(binds[i].device))strcpy_s(k.key[k.count++],binds[i].device);
 return k;
}
inline unsigned pressed(const wheelIn::Frame& f,const Keys& k){
 unsigned hat=0;
 for(int i=0;i<f.count;++i)if(k.has(f.device[i].key))hat|=unsigned(f.device[i].buttons[2]&hatBits);
 return hat;
}
inline void hide(wheelIn::Frame& f,const Keys& k){for(int i=0;i<f.count;++i)if(k.has(f.device[i].key))f.device[i].buttons[2]&=~hatBits;}
inline bool isHat(const wheelIn::Bind& b){return b.kind==wheelIn::Bind::Button&&b.index>=firstHat&&b.index<firstHat+4;}
// original: where the upper filter keeps the function it calls. Finds an own one after a reload.
inline bool attach(void** original){
 using namespace ownFilter;
 if(!readable(original,8)||!executable(*original))return false;
 if(auto d=static_cast<Pad*>(dataOf(*original,padCode));d&&readable(d,sizeof *d)&&d->magic==padMagic){pad=d;return true;}
 auto d=static_cast<Pad*>(memory(sizeof(Pad)));
 if(!d)return false;
 d->original=*original;d->clock=ownFilter::clock();d->keep=d->guard=~0u;d->magic=padMagic;
 void* code=d->clock?build(padCode,d):nullptr;
 if(!code)return false;
 InterlockedExchangePointer(original,code);pad=d;return true;
}
// Any thread, again and again. The game sees the last order for 60 ms at most.
inline void send(unsigned hat,uint64_t now){
 static unsigned last=0;
 auto d=pad.load();
 if(!d||(!hat&&!last))return;
 last=hat;
 if(hat){d->orBits=game(hat);d->orUntil=now+60;d->guardUntil=now+60;}
 else{d->guardUntil=0;d->orUntil=0;d->orBits=0;}
}
}
