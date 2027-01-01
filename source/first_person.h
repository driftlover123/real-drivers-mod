#pragma once
// First person view of the game, switched on by Vodka (F7) or Kerosene. The
// drift chase cam steps aside for it.
namespace fpv {
constexpr Id active=0xE391F2AC5DB3E2CBULL,interior=0x7A1B32DF74B52D9AULL,
 cameraAt=0xF467A691A6ACDFDFULL,entityAt=0x6C660BB25792A0F9ULL;
constexpr unsigned viewType=0xa2e92989u;
// Reasons, for the log.
enum Sign : unsigned { Native=1,Interior=2,Type=4,Close=8,Requested=16 };
struct View {
 bool on=false,asked=false;
 ULONGLONG until=0;
 // While our own camera is on screen, a fresh request has to be believed for a
 // moment. Only then the game's camera shows whether first person is real.
 bool update(ULONGLONG now,unsigned signs,bool scripted){
  bool request=(signs&Requested)!=0;
  if(signs&(Native|Interior|Type|Close)){on=true;until=now+300;}
  else if(request&&!asked&&scripted){on=true;until=now+900;}
  else if(now>=until)on=false;
  asked=request;
  return on;
 }
};
inline View view;
inline unsigned signs=0;
inline bool on(){return view.on;}
// The camera sits in the driver's head, never that close in third person.
inline bool inHead(Vector3 cam,Vector3 ped){
 float z=cam.z-ped.z;
 return std::isfinite(cam.x+cam.y+cam.z)&&std::hypot(cam.x-ped.x,cam.y-ped.y)<.7f&&z>-.2f&&z<1.3f;
}
// Current gameplay camera and the view mode component behind the native. They
// stay readable while a scripted camera is on screen.
inline unsigned engineSigns(uintptr_t base){
 __try{
  if(memcmp((void*)(base+0x5073c10),"\x48\x8b\x05\xd1\xb0\x98\x04\xc3",8)||
     memcmp((void*)(base+0x5073b33),"\x48\x8b\x88\x10\x09\x00\x00\x48\x85\xc9\x74\x1d\x48\x8b\x01\xba\x89\x29\xe9\xa2\xff\x50\x08",23)||
     memcmp((void*)(base+0x5073bc0),"\x83\xb8\x98\x00\x00\x00\x02",7)||
     memcmp((void*)(base+0x5073c20),"\x48\x83\xec\x28\xe8\xa7\x00\x00\x00\x84\xc0\x74\x09\x48\x83\xc4\x28\xe9",18))return 0;
  unsigned out=0;
  auto good=[](uintptr_t p){return p>=65536&&p<0x800000000000ULL&&!(p&7);};
  auto director=*reinterpret_cast<uintptr_t*>(base+0x99fece8);
  if(good(director)){
   auto cam=*reinterpret_cast<uintptr_t*>(director+0x910);
   if(good(cam)){
    auto table=*reinterpret_cast<uintptr_t*>(cam);
    if(good(table)&&reinterpret_cast<bool(*)(uintptr_t,unsigned)>(*reinterpret_cast<uintptr_t*>(table+8))(cam,viewType))out|=Type;
   }
  }
  auto mode=reinterpret_cast<uintptr_t(*)()>(base+0x5073c20)();
  if(good(mode)&&(*reinterpret_cast<int*>(mode+0x98)==2||*reinterpret_cast<int*>(mode+0xa8)==2))out|=Requested;
  return out;
 }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
inline void update(Entity ped,bool inCar,bool scripted){
 if(getGameVersion()!=1794606036U)return;
 unsigned s=0;
 if(inCar){
  if(nativeExists(active)&&invoke<BOOL>(active,FALSE,FALSE,FALSE))s|=Native;
  if(nativeExists(interior)&&invoke<BOOL>(interior))s|=Interior;
  if(nativeExists(cameraAt)&&nativeExists(entityAt)&&inHead(invoke<Vector3>(cameraAt),invoke<Vector3>(entityAt,ped,FALSE)))s|=Close;
  s|=engineSigns(uintptr_t(getGameBase()));
 }
 bool before=view.on;
 signs=s;
 if(view.update(GetTickCount64(),s,scripted)!=before){
  char line[110];sprintf_s(line,"[RealDriversMod] First person view %s signs=%u",view.on?"on":"off",s);logLine(line);
 }
}
}
