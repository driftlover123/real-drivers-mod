#pragma once
#include <string>
#include <vector>
#include "wheel_logic.h"
// Vodka reads every device that SDL knows as a gamepad. Some handbrakes and pedals
// share the ID of a real pad (046D:C219 is a Logitech F710). Their resting axis then
// looks like a stick held at its end, and the player turns in circles. Devices with a
// binding in this mod lose their gamepad mapping in SDL. The layer then reads zeros,
// while DirectInput still delivers all values to this mod.
namespace padMute {
struct Sdl {
 uint32_t*(__cdecl* joysticks)(int*)=nullptr;
 uint16_t(__cdecl* vendor)(uint32_t)=nullptr;
 uint16_t(__cdecl* product)(uint32_t)=nullptr;
 char*(__cdecl* mapping)(uint32_t)=nullptr;
 bool(__cdecl* set)(uint32_t,const char*)=nullptr;
 int(__cdecl* add)(const char*)=nullptr;
 void(__cdecl* release)(void*)=nullptr;
 bool load(HMODULE m){
  auto take=[&](auto& f,const char* name){f=reinterpret_cast<std::remove_reference_t<decltype(f)>>(GetProcAddress(m,name));return f!=nullptr;};
  return m&&take(joysticks,"SDL_GetJoysticks")&&take(vendor,"SDL_GetJoystickVendorForID")&&take(product,"SDL_GetJoystickProductForID")&&
   take(mapping,"SDL_GetGamepadMappingForID")&&take(set,"SDL_SetGamepadMapping")&&take(add,"SDL_AddGamepadMapping")&&take(release,"SDL_free");
 }
};
inline Sdl sdl;
struct Muted {char key[10];std::string original;};
inline std::vector<Muted> muted;
inline bool bound(const char* key){
 for(const auto& b:wheelIn::binds)if(b.kind&&!strncmp(b.device,key,9))return true;
 return false;
}
// An empty mapping has only the platform or checksum left, no "a:b0" entries.
inline bool empty(const std::string& map){return map.find(",*,")!=std::string::npos&&map.find(":b")==std::string::npos&&map.find(":a")==std::string::npos;}
inline void restore(bool all){
 for(size_t i=0;i<muted.size();){
  if(!all&&bound(muted[i].key)){++i;continue;}
  sdl.add(muted[i].original.c_str());
  char line[100];sprintf_s(line,"[RealDriversMod] Device %s is a gamepad again",muted[i].key);logLine(line);
  muted.erase(muted.begin()+i);
 }
}
inline void update(bool enabled){
 if(!sdl.release&&!sdl.load(GetModuleHandleW(L"SDL3.dll")))return;
 restore(!enabled);
 if(!enabled)return;
 int n=0;uint32_t* list=sdl.joysticks(&n);
 if(!list)return;
 for(int i=0;i<n;++i){
  char key[10];sprintf_s(key,"%04X:%04X",sdl.vendor(list[i]),sdl.product(list[i]));
  // XInput pads never get a binding, so the controller keeps its mapping.
  if(!bound(key))continue;
  char* map=sdl.mapping(list[i]);
  if(!map)continue;
  const std::string text=map;sdl.release(map);
  if(empty(text)||!sdl.set(list[i],nullptr))continue;
  bool known=false;for(auto& m:muted)known=known||!strcmp(m.key,key);
  if(!known){Muted m;strcpy_s(m.key,key);m.original=text;muted.push_back(m);}
  char line[120];sprintf_s(line,"[RealDriversMod] Device %s no longer acts as a gamepad in the game",key);logLine(line);
 }
 sdl.release(list);
}
}
