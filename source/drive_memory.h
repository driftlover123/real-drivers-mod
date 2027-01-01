#pragma once
// Remembers Drive Layout, Final Drive and gear ratios for each car. The game has no place for them
// in the save file, so RealDriversMod.ini keeps them in [DriveLayouts] and
// [FinalDrives] and [GearRatios] under model and plate.
namespace driveMemory {
constexpr Id modelOf=0x6DEF2C9A2589560CULL;
constexpr const wchar_t* section=L"DriveLayouts";
constexpr const wchar_t* finalSection=L"FinalDrives"; // percent of the original ratio
constexpr const wchar_t* gearSection=L"GearRatios"; // percent: reverse, gear 1, gear 2 and so on
constexpr const wchar_t* names[]={L"Stock",L"FWD",L"RWD",L"AWD"};
static_assert(std::size(names)==std::size(driveNames));
// Key in the file, empty without a readable plate.
inline std::wstring keyFor(U model,const char (&plate)[8]){
 std::wstring text;
 bool visible=false;
 for(char c:plate){
  if(!c)break;
  if(c<0x20||c>0x7e)return {};
  bool letter=(c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z');
  visible|=letter;text+=letter?wchar_t(c):L'_';
 }
 // The game fills the same plate with spaces at the end or leaves them out.
 while(!text.empty()&&text.back()==L'_')text.pop_back();
 if(!model||!visible)return {};
 wchar_t head[12];swprintf_s(head,L"%08X_",model);
 return head+text;
}
// Plate inside the mod component of the vehicle, eight characters at +0x508.
inline bool readPlate(Entity v,char (&plate)[8]){
 auto base=uintptr_t(getGameBase());
 if(!base||getGameVersion()!=1794606036U)return false;
 __try{
  if(memcmp((void*)(base+0x4e681d0),"\xb8\x11\x05\x00\x00\x48\x8d\x15\xd4\x71\xd5\x05\xc4\xe2\x78\xf7",16))return false;
  auto good=[](uintptr_t p){return p>=65536&&p<0x800000000000ULL&&!(p&7);};
  alignas(16) Id guid[]={v.a,v.b};
  auto p=reinterpret_cast<uintptr_t(*)(const void*)>(base+0xd35050)(guid);
  if(!good(p))return false;
  U ecs=*reinterpret_cast<U*>(p+0x9c);
  if(!ecs)return false;
  auto fitted=reinterpret_cast<uintptr_t(*)(U)>(base+0x4e681d0)(ecs);
  if(!good(fitted))return false;
  memcpy(plate,reinterpret_cast<void*>(fitted+0x508),sizeof plate);
  return true;
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline std::wstring identify(Entity v){
 char plate[8]{};
 if(!v.valid()||!readPlate(v,plate)||!nativeExists(modelOf))return {};
 return keyFor(invoke<U>(modelOf,v),plate);
}
inline int load(const std::wstring& key){
 wchar_t text[16]{};
 if(key.empty()||!binds::path[0])return 0;
 GetPrivateProfileStringW(section,key.c_str(),L"",text,16,binds::path);
 for(int i=1;i<int(std::size(names));++i)if(!_wcsicmp(text,names[i]))return i;
 return 0;
}
// Stock needs no entry.
inline bool save(const std::wstring& key,int layout){
 return !key.empty()&&binds::path[0]&&WritePrivateProfileStringW(section,key.c_str(),layout?names[layout]:nullptr,binds::path);
}
inline int loadFinal(const std::wstring& key){
 wchar_t text[16]{};
 if(key.empty()||!binds::path[0])return 100;
 GetPrivateProfileStringW(finalSection,key.c_str(),L"",text,16,binds::path);
 wchar_t* end=nullptr;long v=wcstol(text,&end,10);
 const auto& s=settings[opt::FinalDrive-modeRow];
 return end==text||*end||v<s.low||v>s.high?100:int(v);
}
inline bool saveFinal(const std::wstring& key,int percent){
 return !key.empty()&&binds::path[0]&&WritePrivateProfileStringW(finalSection,key.c_str(),percent==100?nullptr:std::to_wstring(percent).c_str(),binds::path);
}
struct Gears {
 int v[gearSet::slots];
 Gears(){for(int& p:v)p=100;}
 bool stock()const{for(int p:v)if(p!=100)return false;return true;}
 bool operator==(const Gears& o)const{return !memcmp(v,o.v,sizeof v);}
 static Gears now(){Gears g;memcpy(g.v,gearPercent,sizeof g.v);return g;}
 void use()const{memcpy(gearPercent,v,sizeof v);}
};
// One damaged value makes the whole entry worthless, the gears have to fit together.
inline Gears loadGears(const std::wstring& key){
 wchar_t text[128]{};
 Gears g;
 if(key.empty()||!binds::path[0]||!GetPrivateProfileStringW(gearSection,key.c_str(),L"",text,128,binds::path))return g;
 const wchar_t* p=text;
 for(int i=0;i<gearSet::slots;++i){
  wchar_t* end=nullptr;const long v=wcstol(p,&end,10);
  const auto& s=settings[opt::GearR-modeRow+i];
  if(end==p||v<s.low||v>s.high||*end!=(i+1<gearSet::slots?L',':L'\0'))return Gears{};
  g.v[i]=int(v);p=end+1;
 }
 return g;
}
inline bool saveGears(const std::wstring& key,const Gears& g){
 std::wstring text;
 for(int p:g.v){if(!text.empty())text+=L',';text+=std::to_wstring(p);}
 return !key.empty()&&binds::path[0]&&WritePrivateProfileStringW(gearSection,key.c_str(),g.stock()?nullptr:text.c_str(),binds::path);
}
inline Gears storedGears;
// Up to 0.29.0 those spaces were part of the key, so one car could have two entries.
// Moves them to the common key. A value that is already there wins.
inline void adoptPadded(const std::wstring& key){
 constexpr size_t longest=9+8; // model, line and eight characters
 if(key.empty()||!binds::path[0])return;
 for(auto part:{section,finalSection,gearSection}){
  wchar_t text[128]{};
  bool taken=GetPrivateProfileStringW(part,key.c_str(),L"",text,128,binds::path)!=0;
  for(auto old=key+L'_';old.size()<=longest;old+=L'_'){
   if(!GetPrivateProfileStringW(part,old.c_str(),L"",text,128,binds::path))continue;
   if(!taken&&!WritePrivateProfileStringW(part,key.c_str(),text,binds::path))continue;
   taken=true;WritePrivateProfileStringW(part,old.c_str(),nullptr,binds::path);
  }
 }
}
inline Entity known{};
inline std::wstring carKey;
inline int stored=0,storedFinal=100;
inline ULONGLONG retry=0,entered=0,dirty=0;
inline bool warned=false;
inline void say(const char* what,int layout){
 char line[140];sprintf_s(line,"[RealDriversMod] Drive Layout %s: %s (%ls)",what,driveNames[layout],carKey.c_str());logLine(line);
}
inline void sayFinal(const char* what,int percent){
 char line[140];sprintf_s(line,"[RealDriversMod] Final Drive %s: %d%% (%ls)",what,percent,carKey.c_str());logLine(line);
}
inline void sayGears(const char* what,const Gears& g){
 char line[200];int n=sprintf_s(line,"[RealDriversMod] Gear ratios %s (%ls):",what,carKey.c_str());
 for(int p:g.v)n+=sprintf_s(line+n,sizeof line-n," %d",p);
 logLine(line);
}
inline void flush(){
 dirty=0;
 if(carKey.empty())return;
 if(driveLayout!=stored){
  say(save(carKey,driveLayout)?"saved":"could not be saved",driveLayout);
  stored=driveLayout;
 }
 if(finalDrive!=storedFinal){
  sayFinal(saveFinal(carKey,finalDrive)?"saved":"could not be saved",finalDrive);
  storedFinal=finalDrive;
 }
 if(const Gears g=Gears::now();!(g==storedGears)){
  sayGears(saveGears(carKey,g)?"saved":"could not be saved",g);
  storedGears=g;
 }
}
template<class Identify> void track(Entity v,ULONGLONG now,Identify find){
 if(!(known==v)){
  flush();
  known=v;carKey.clear();stored=driveLayout=0;storedFinal=finalDrive=100;storedGears=Gears{};storedGears.use();dirty=retry=0;entered=now;warned=false;
 }
 if(!v.valid())return;
 if(carKey.empty()){
  if(now<retry)return;
  retry=now+250;carKey=find(v);
  if(carKey.empty()){
   if(!warned&&now-entered>5000){warned=true;logLine("[RealDriversMod] Drive Layout and Final Drive: no plate found, this car is not remembered");}
   return;
  }
  adoptPadded(carKey);
  stored=load(carKey);
  // A choice made before the car was recognized wins.
  if(!driveLayout&&stored){driveLayout=stored;say("restored",stored);}
  storedFinal=loadFinal(carKey);
  if(finalDrive==100&&storedFinal!=100){finalDrive=storedFinal;sayFinal("restored",storedFinal);}
  storedGears=loadGears(carKey);
  if(Gears::now().stock()&&!storedGears.stock()){storedGears.use();sayGears("restored",storedGears);}
 }
 if(driveLayout==stored&&finalDrive==storedFinal&&Gears::now()==storedGears)dirty=0;
 else if(!dirty)dirty=now;
 else if(now-dirty>=1000)flush();
}
}
void syncVehicle(Entity v){driveMemory::track(v,GetTickCount64(),driveMemory::identify);}
