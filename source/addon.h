#pragma once
#include <atomic>
#include <cstdio>
#include "kerosene_addon.h"
// Lets Kerosene list the mod, switch it off and on, and update it from the Workshop.
// The tuning menu stays the mod's own. Without Kerosene none of this is ever called.
#define ADDON_VERSION "0.30.9"
#define ADDON_ID "realdriversmod.vehicle" // names the saved state in Kerosene, never change it
#define ADDON_NAME "Real Driver's Mod"
namespace addon {
// Off: the tick hands everything back to the game, see tick().
inline std::atomic<bool> on{true};
inline const KeroseneApiV1* api=nullptr;
inline KeroItem active=0;
// "Open Mod Menu" on the page. An addon cannot close Kerosene's menu, and both menus
// use the same buttons, so ours waits until the player has closed the other one.
struct Opener {
 std::atomic<bool> host{false},wanted{false};
 std::atomic<unsigned long long> closed{0};
 void ask(){wanted=true;}
 void hostMenu(bool open,unsigned long long now){
  if(!open)closed=now;
  host=open;
 }
 // True once. BUSY: a button that closed the other menu is still down, it would close ours.
 bool take(unsigned long long now,bool busy){
  if(!wanted||host)return false;
  const unsigned long long since=closed;
  const unsigned long long age=now>since?now-since:0;
  if(age>3000){wanted=false;return false;} // something else took the screen
  if(age<150||busy)return false;
  wanted=false;return true;
 }
 void clear(){host=false;wanted=false;closed=0;}
};
inline Opener opener;
inline void KEROSENE_CALL openMenu(void*){
 if(!on){if(api)api->notify(api->context,"Switch Active on first.");return;}
 opener.ask();
 if(api)api->notify(api->context,"Close this menu. The mod menu opens right after.");
}
inline void KEROSENE_CALL hostMenu(void*,const KeroEventV1* event){
 opener.hostMenu(event->type==KEROSENE_EVENT_MENU_OPENED,GetTickCount64());
}
inline void KEROSENE_CALL toggled(void*,int32_t value){on=value!=0;}
inline void KEROSENE_CALL effectsOff(void*,const KeroEventV1*){
 on=false;
 if(api)api->item_set_toggle(api->context,active,0);
}
inline void KEROSENE_CALL menuKey(void*,char* out,uint32_t size){
 char name[40];binds::label(binds::Menu,name);
 snprintf(out,size,"%s",name);
}
inline void KEROSENE_CALL version(void*,char* out,uint32_t size){snprintf(out,size,"%s",ADDON_VERSION);}
}
KEROSENE_ADDON_MANIFEST(ADDON_ID,ADDON_NAME,ADDON_VERSION,1);
extern "C" KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out){
 // Kerosene asks this first and only starts the addon if the player has not switched it off.
 addon::on=false;
 out->abi_major=KEROSENE_ADDON_ABI_MAJOR;
 out->abi_minor=1; // events, Kerosene 0.10.0
 snprintf(out->id,sizeof out->id,"%s",ADDON_ID);
 snprintf(out->name,sizeof out->name,"%s",ADDON_NAME);
 snprintf(out->version,sizeof out->version,"%s",ADDON_VERSION);
 return KEROSENE_OK;
}
extern "C" KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api){
 if(api->abi_major!=KEROSENE_ADDON_ABI_MAJOR)return KEROSENE_UNSUPPORTED_ABI;
 addon::api=api;
 void* c=api->context;
 const KeroMenu page=api->menu_create(c,ADDON_NAME);
 addon::active=api->add_toggle(c,page,"Active","Off gives the car, camera and sounds back to the game.",1,addon::toggled,nullptr);
 api->add_action(c,page,"Open Mod Menu","Press this, then close this menu. The mod menu opens right after.",addon::openMenu,nullptr);
 api->add_info(c,page,"Mod Menu Key","Opens the mod menu directly. Is the key already in use? Open the menu above and change it under Main Settings.",addon::menuKey,nullptr);
 api->add_info(c,page,"Version","The installed version of Real Driver's Mod.",addon::version,nullptr);
 api->subscribe(c,KEROSENE_EVENT_EFFECTS_OFF,addon::effectsOff,nullptr);
 addon::opener.clear();
 // Kerosene started us from its own code, so its menu may already be open. The next event tells.
 api->subscribe(c,KEROSENE_EVENT_MENU_OPENED,addon::hostMenu,nullptr);
 api->subscribe(c,KEROSENE_EVENT_MENU_CLOSED,addon::hostMenu,nullptr);
 addon::on=true;
 return KEROSENE_OK;
}
extern "C" KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void){addon::on=false;addon::api=nullptr;addon::opener.clear();}
