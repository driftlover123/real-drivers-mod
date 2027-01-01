#pragma once
// Keep physical part indices stable. Folder entries are never used as axes.
namespace pages {
// Main is the list of categories. Every page except Main has a folder row on its parent page.
enum Page { Main, MainSettings, CarSetup, PadSettings, WheelSettings, Keys, Camera, Hud, Visuals, Advanced,
 WheelKeys, WheelForce, WheelStability, WheelGears, WheelCar, WheelView, ChasePage, FirstPerson,
 Drivetrain, GearPage, Chassis, Pages };
constexpr int folder(Page p){return count+p-1;}
constexpr int firstKey=folder(Pages),firstWheel=firstKey+binds::Size;
constexpr bool folderId(int i){return i>=count&&i<firstKey;}
constexpr int homeItems[]={folder(MainSettings),folder(CarSetup),folder(PadSettings),folder(WheelSettings),folder(Keys),
 folder(Camera),folder(Hud),folder(Visuals),folder(Advanced)};
constexpr int mainItems[]={opt::Physics,opt::Grip,opt::ChaseCam,firstKey+binds::Menu};
constexpr int carItems[]={folder(Drivetrain),folder(Chassis)};
constexpr int driveItems[]={opt::Layout,opt::FinalDrive,folder(GearPage)};
constexpr int ratioItems[]={opt::Gear1,opt::Gear1+1,opt::Gear1+2,opt::Gear1+3,opt::Gear1+4,opt::Gear1+5,opt::Gear1+6,opt::Gear1+7,opt::Gear1+8,opt::Gear1+9,opt::GearR};
constexpr int chassisItems[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13};
constexpr int padItems[]={opt::YawCorrection,opt::Caster,opt::StickSpeed,opt::ExtraSteering,opt::SpeedThreshold,opt::CounterFilter,
 opt::YawInertia,opt::DriftEntry,opt::FullAssist,opt::AwdSteering,opt::AwdCaster,opt::AwdYaw};
constexpr int wheelSetItems[]={opt::WheelInput,folder(WheelKeys),folder(WheelForce),folder(WheelStability)};
constexpr int keyItems[]={firstKey+binds::Menu,firstKey+binds::Toggle,firstKey+binds::Down,
 firstKey+binds::Up,firstKey+binds::Clutch,firstKey+binds::PadToggle,firstKey+binds::PadDown,
 firstKey+binds::PadUp,firstKey+binds::PadClutch,firstKey+binds::PageDown,firstKey+binds::PageUp,
 firstKey+binds::NumDown,firstKey+binds::NumUp};
constexpr int cameraItems[]={folder(ChasePage),folder(FirstPerson)};
constexpr int chaseItems[]={opt::ChaseCam,opt::ChaseKinds,opt::CamDistance,opt::CamHeight,opt::CamAim,opt::CamFov,opt::CamFollow,opt::CamLook,opt::NoseBias};
constexpr int firstPersonItems[]={opt::FpvFov,opt::FpvDrift,opt::FpvSteer,opt::FpvLimit,opt::CamFollow,opt::CabinRange,opt::CabinSmooth};
constexpr int hudItems[]={opt::HudShow,opt::HudSize,opt::HudUnit};
constexpr int visualItems[]={opt::Squeal,opt::MarkStrength,opt::MarkWidth,opt::WheelAngle};
constexpr int advancedItems[]={opt::SlipLoss,opt::LockLoss,opt::ExtraLock,opt::Shifts,opt::AutoGear,opt::EngineInertia,opt::ClutchKick,opt::RecoverPower,opt::BoostTime,
 opt::HandLock,opt::PedalMix};
constexpr int wheelKeyItems[]={firstWheel+wheelIn::Steering,opt::ForceInvert,firstWheel+wheelIn::Throttle,firstWheel+wheelIn::Brake,
 firstWheel+wheelIn::Clutch,firstWheel+wheelIn::Handbrake,firstWheel+wheelIn::ManualMode,opt::WheelDpad,folder(WheelGears),folder(WheelCar),folder(WheelView)};
constexpr int gearItems[]={firstWheel+wheelIn::ShiftUp,firstWheel+wheelIn::ShiftDown,
 firstWheel+wheelIn::Gear1,firstWheel+wheelIn::Gear2,firstWheel+wheelIn::Gear3,firstWheel+wheelIn::Gear4,
 firstWheel+wheelIn::Gear5,firstWheel+wheelIn::Gear6,firstWheel+wheelIn::Gear7,firstWheel+wheelIn::GearR};
constexpr int functionItems[]={firstWheel+wheelIn::TurnLeft,firstWheel+wheelIn::TurnRight,firstWheel+wheelIn::Hazard,firstWheel+wheelIn::Horn,firstWheel+wheelIn::Nitro,
 firstWheel+wheelIn::Lights,firstWheel+wheelIn::HighBeam,firstWheel+wheelIn::InteriorLight,firstWheel+wheelIn::Roof,firstWheel+wheelIn::Windows,
 firstWheel+wheelIn::Hood,firstWheel+wheelIn::Trunk,firstWheel+wheelIn::Engine,firstWheel+wheelIn::ExitCar,
 firstWheel+wheelIn::Repair,firstWheel+wheelIn::Flip};
constexpr int viewItems[]={firstWheel+wheelIn::OpenMap,firstWheel+wheelIn::NextCamera,firstWheel+wheelIn::LookBack,firstWheel+wheelIn::CinematicCam,firstWheel+wheelIn::ChaseSwitch,
 firstWheel+wheelIn::HudSwitch,firstWheel+wheelIn::NextRadio,firstWheel+wheelIn::PrevRadio,firstWheel+wheelIn::NextTrack};
constexpr int forceItems[]={opt::ForceStrength,opt::ForceTest,opt::CasterTrail,opt::SelfCenter,opt::UndersteerLoss,opt::ForceDamping,opt::WheelShake,opt::WheelPop,opt::ForceMethod};
constexpr int stabilityItems[]={opt::Ratio,opt::Center,opt::WheelLead,opt::YawBrake,opt::YawLimit,opt::Straight,opt::RearAxle,opt::WheelInertia};
struct List {const int* ids;int size;const char* title;Page parent;const char* hint;};
template<int N>constexpr List list(const int (&ids)[N],const char* title,Page parent,const char* hint){return {ids,N,title,parent,hint};}
// Same order as Page.
constexpr List sections[]={
 list(homeItems,"Menu",Main,""),
 list(mainItems,"Main Settings",Main,"The most important settings. Start here."),
 list(carItems,"Car Specific Setup",Main,"Drivetrain, suspension, wheels and camber of this car."),
 list(padItems,"Keyboard / Controller Settings",Main,"Steering help for keyboard and controller only."),
 list(wheelSetItems,"FFB Wheel Settings",Main,"Assign and tune your wheel, pedals and shifter."),
 list(keyItems,"Keybindings",Main,"Keys and controller buttons of the mod."),
 list(cameraItems,"Camera",Main,"Drift chase cam and first person view."),
 list(hudItems,"HUD",Main,"Tachometer with gear and speed."),
 list(visualItems,"Sound and Visuals",Main,"Tire sound, tire marks and wheel visuals."),
 list(advancedItems,"Advanced",Main,"Grip, steering lock, shifting, engine and handbrake. For all inputs."),
 list(wheelKeyItems,"Wheel Bindings",WheelSettings,"Assign axes and buttons. Shows connected devices."),
 list(forceItems,"Force Feedback",WheelSettings,"How strong and how your wheel pulls."),
 list(stabilityItems,"Steering and Stability",WheelSettings,"Steering ratio and helpers that calm the car."),
 list(gearItems,"Shifter and Gears",WheelKeys,"Paddles and gear lever."),
 list(functionItems,"Car Functions",WheelKeys,"Nitro, turn signals, lights, roof, repair, flip and more."),
 list(viewItems,"Camera, HUD and Radio",WheelKeys,"Map, views, radio stations and switches of the mod."),
 list(chaseItems,"Drift Chase Cam",Camera,"Camera behind the car that follows the drift."),
 list(firstPersonItems,"First Person View",Camera,"View and steering wheel from the driver's seat."),
 list(driveItems,"Drivetrain",CarSetup,"Driven wheels, final drive and gear ratios."),
 list(ratioItems,"Gear Ratios",Drivetrain,"Change every gear on its own. Shows the speed of each gear."),
 list(chassisItems,"Wheels and Suspension",CarSetup,"Ride height, track width, wheel width, spacers and camber.")
};
static_assert(std::size(sections)==Pages);
// These rows are offered on two pages on purpose.
constexpr bool twice(int id){return id==firstKey+binds::Menu||id==opt::ChaseCam||id==opt::CamFollow;}
constexpr bool complete(){
 int hits[firstWheel+wheelIn::Items]{};
 for(int p=0;p<Pages;++p)for(int i=0;i<sections[p].size;++i){
  const int id=sections[p].ids[i];++hits[id];
  if(folderId(id)&&sections[id-count+1].parent!=p)return false;
 }
 for(int id=0;id<firstWheel+wheelIn::Items;++id)if(hits[id]!=(twice(id)?2:1))return false;
 return true;
}
static_assert(complete(),"Every option must appear, and only the listed ones twice");
constexpr bool showsDevices(Page p){return p==WheelKeys||p==WheelForce||p==WheelGears||p==WheelCar||p==WheelView;}
// The gear page only lists the gears of this car, reverse comes last.
inline int gearRows(){return gearView.forward?gearView.forward:6;}
inline int rowsOf(int page){return page==GearPage?gearRows()+int(!gearView.forward||gearView.reverse):sections[page].size;}
inline int rowAt(int page,int k){return page==GearPage&&k>=gearRows()?opt::GearR:sections[page].ids[k];}
// Keeps page and row while the menu is closed.
struct Navigation{
 Page page=Main;
 int selected[Pages]{};
 int cursor()const{return std::min(selected[page],rowsOf(page)-1);}
 int item()const{return rowAt(page,cursor());}
 void move(bool up,bool down){
  int size=rowsOf(page);
  selected[page]=(cursor()+size+int(down)-int(up))%size;
 }
 bool enter(){
  if(!folderId(item()))return false;
  page=Page(item()-count+1);return true;
 }
 bool back(){if(page==Main)return false;page=sections[page].parent;return true;}
};
inline const char* hint(int id){
 if(folderId(id))return sections[id-count+1].hint;
 if(id>=firstWheel)return wheelIn::hint(id-firstWheel);
 if(id>=firstKey){
  if(*binds::message)return binds::message;
  if(binds::capture>=0)return binds::pad(id-firstKey)?"Press a controller button. Backspace cancels.":"Press a key. Backspace cancels.";
  return binds::optional(id-firstKey)?"Delete clears this optional binding.":"Assigning a used input swaps bindings.";
 }
 if(id<modeRow)return status;
 const auto& set=settings[id-modeRow];
 const bool noPhysics=active.valid()&&!physicsActive;
 constexpr const char* needsPhysics="Only works while Real Driver's Physics is on.";
 // Rows that only a wheel uses.
 for(const auto page:{WheelForce,WheelStability})for(int i=0;i<sections[page].size;++i)
  if(sections[page].ids[i]==id&&!wheelEnabled)return "Turn on Wheel Input first.";
 if(id>=opt::GearR&&id<=opt::Gear10){
  if(*gearNote)return gearNote;
  if(active.valid()&&!gearView.forward)return "Not available in this vehicle.";
  if(*set.value==100)return "Original ratio of this gear.";
 }
 switch(id){
 case opt::Physics:
  if(physicsMode==modeOn)return "Always active, with automatic and manual shifting.";
  if(physicsMode==modeOff)return "The car drives like in the original game.";
  break;
 case opt::Layout:
  if(!driveLayout)return "Original drivetrain of this car.";
  if(!physicsActive)return needsPhysics;
  if(active.valid()&&!layoutFits)return "Only works with four wheels. Using stock.";
  if((drift::ready.load()&17)!=17||(drift::fault.load()&17))return "Drivetrain Layout unavailable. Using stock.";
  break;
 case opt::FinalDrive:
  if(active.valid()&&!finalStock)return "Not available in this vehicle.";
  if(finalDrive==100)return "Original ratio of this car.";
  break;
 case opt::CabinRange:if(!steeringWheel)return "Original animation, shows the steering input only.";break;
 case opt::CabinSmooth:if(!steeringWheel)return "Set Steering Wheel Range first.";break;
 case opt::Grip:if(baseGrip==gripStock)return "Uses the original tire grip of this car.";break;
 case opt::AutoGear:
  if(!autoGearPlus)return "Uses the gears that the game selects.";
  if(physicsMode!=modeOn)return "Needs Real Driver's Physics set to Always On.";
  if(!gearUp::ready&&physicsActive)return "Waiting for automatic gear control...";
  break;
 case opt::EngineInertia:if(noPhysics)return needsPhysics;if(!engineInertia)return "Original inertia of the vehicle.";break;
 case opt::ClutchKick:if(noPhysics)return needsPhysics;break;
 case opt::WheelDpad:if(!wheelEnabled)return "Turn on Wheel Input first.";break;
 case opt::WheelInput:if(!wheelEnabled)return "Only controller and keyboard drive.";break;
 case opt::YawBrake:case opt::YawLimit:case opt::Straight:case opt::RearAxle:if(noPhysics)return needsPhysics;break;
 case opt::ForceStrength:
  if(wheelIn::binds[wheelIn::Steering].kind&&!wheelIn::motorOpen.load())return "No force feedback motor on the assigned wheel.";
  break;
 case opt::ForceTest:if(const char* t=wheelIn::testText();*t)return t;break;
 case opt::WheelShake:case opt::WheelPop:
  if(!wheelShake&&wheelPop<=50)return "The controller vibrates like in the original game.";
  if(!ffbStrength)return "Set Force Feedback first.";
  if(!(effects::ready.load()&64)||(effects::fault.load()&64))return "Unavailable right now.";
  break;
 case opt::HudShow:
  if(hudMode==modeOn)return "Also shows with automatic shifting.";
  if(hudMode==modeOff)return "The tachometer never shows.";
  break;
 case opt::HudSize:case opt::HudUnit:if(hudMode==modeOff)return "The HUD is switched off.";break;
 case opt::FpvFov:case opt::FpvLimit:case opt::FpvDrift:case opt::FpvSteer:
  if(id==opt::FpvFov&&fpvFov==fpvFovStock)return "Uses the game's own field of view.";
  if(id!=opt::FpvFov&&!fpvLimit)return id==opt::FpvLimit?"First person looks straight ahead.":"Set First Person Look Limit first.";
  if(!(effects::ready.load()&32)||(effects::fault.load()&32))return "Unavailable right now.";
  break;
 case opt::ChaseCam:case opt::ChaseKinds:case opt::NoseBias:case opt::CamDistance:case opt::CamHeight:case opt::CamAim:case opt::CamFov:case opt::CamFollow:case opt::CamLook:
  // Follow Speed also serves the first person view.
  if(id==opt::CamFollow&&fpvLimit&&(fpv::on()||cameraMode==modeOff))break;
  if(cameraMode==modeOff)return id==opt::ChaseCam?"Uses the game's own camera.":"Turn on Drift Chase Cam first.";
  if(id==opt::ChaseKinds)break;
  if(active.valid()&&chaseSkipped)return "This vehicle keeps the game's camera. See Vehicles.";
  if(fpv::on())return "Paused in first person view.";
  if(chase::failed)return "Camera unavailable. Switch it off and on to retry.";
  if(id==opt::ChaseCam&&cameraMode==modeOn)return "Always active, with automatic and manual shifting.";
  break;
 }
 if(physicsActive&&active.valid()){
  if(drift::fault.load()&set.flag)return "Physics error. This feature is unavailable.";
  if((id==opt::YawInertia||id==opt::WheelInertia||id==opt::YawBrake||id==opt::YawLimit||id==opt::Straight||id==opt::RearAxle)&&*set.value&&!yawAvailable)return "Yaw control unavailable.";
  if(set.flag&&!(drift::ready.load()&set.flag))return "Waiting for vehicle physics...";
 }
 return set.description;
}
inline void format(int id,char (&out)[40]){
 if(id>=firstWheel){
  if(wheelIn::learn.item==id-firstWheel)strcpy_s(out,id-firstWheel<=wheelIn::Handbrake?"Move it":"Press it");
  else wheelIn::place(wheelIn::binds[id-firstWheel],out);
  return;
 }
 if(id>=firstKey){binds::label(id-firstKey,out);return;}
 if(folderId(id)){strcpy_s(out,">");return;}
 if(id<modeRow){
  auto& a=axes[id];
  if(!active.valid()||!a.readable){strcpy_s(out,"--");return;}
  int j=a.index();
  if(j>=0)sprintf_s(out,"%02d",a.list[j].number);
  else strcpy_s(out,a.current?"Custom":"Stock");
  return;
 }
 int* key=settings[id-modeRow].value;
 int v=*key;
 if(key==&wheelTest)strcpy_s(out,wheelIn::order.testState.load()==wheelIn::MotorTest::Running?"Testing":"Start");
 else if(key==&wheelMethod)sprintf_s(out,"%d",v);
 else if(key==&physicsMode||key==&cameraMode||key==&hudMode)strcpy_s(out,modeNames[v]);
 else if(key==&yawLimit&&v)sprintf_s(out,"%d°/s",v);
 else if(key==&cameraDistance||key==&cameraHeight||key==&cameraAim)sprintf_s(out,"%.2f m",v*.01);
 else if(key==&chaseVehicles)strcpy_s(out,v?"Cars and Bikes":"Cars Only");
 else if(key==&hudMph)strcpy_s(out,v?"mph":"km/h");
 else if(key==&cameraFov)sprintf_s(out,"%d°",v);
 else if(key==&frontBrake)strcpy_s(out,v?"Front only":"Stock");
 else if(key==&awdCaster||key==&awdYaw)sprintf_s(out,"%.2fx",v*.01);
 else if(key==&driveLayout)strcpy_s(out,driveNames[v]);
 else if(key==&finalDrive){
  if(!finalStock){if(v==100)strcpy_s(out,"Stock");else sprintf_s(out,"%+d%%",v-100);}
  else if(v==100)sprintf_s(out,"Stock %.2f",finalStock);
  else sprintf_s(out,"%.2f (%+d%%)",finalStock*v*.01f,v-100);
 }
 else if(key>=gearPercent&&key<gearPercent+gearSet::slots){
  const float stock=gearView.stock[key-gearPercent];
  if(!gearView.forward||!stock){if(v==100)strcpy_s(out,"Stock");else sprintf_s(out,"%+d%%",v-100);}
  else if(v==100)sprintf_s(out,"Stock %.2f",stock);
  else sprintf_s(out,"%.2f (%+d%%)",stock*v*.01f,v-100);
 }
 else if(key==&autoGearPlus)strcpy_s(out,!v?"Off":v==1?"+1 Gear":"+2 Gears");
 else if(key==&stockShifts)strcpy_s(out,v?"Stock":"Instant");
 else if(key==&wheelEnabled||key==&ffbInvert||key==&wheelDpad)strcpy_s(out,v?"On":"Off");
 else if(key==&boostMs)sprintf_s(out,"%.1f s",v*.001);
 else if(key==&stickRate)sprintf_s(out,"%d°/s",v);
 else if(key==&limitSpeed)sprintf_s(out,"%d km/h",v);
 else if(key==&driftCap)sprintf_s(out,"±%d°",v);
 else if(key==&driftStart||key==&driftFull)sprintf_s(out,"%d°",v);
 else if(key==&smoothMs||key==&wheelLead){if(key==&wheelLead&&!v)sprintf_s(out,"Off");else sprintf_s(out,"%d ms",v);}
 else if((key==&baseGrip&&v==gripStock)||((key==&wheelVisual||key==&steeringWheel)&&!v)||(key==&fpvFov&&v==fpvFovStock))strcpy_s(out,"Stock");
 else if(key==&steeringWheel)sprintf_s(out,"%d°",v);
 else if(!v)strcpy_s(out,"Off");
 else if(key==&fpvLimit||key==&fpvFov||key==&fpvSteer)sprintf_s(out,"%d°",v);
 else if(key==&awdSteer)sprintf_s(out,"+%d°",v);
 else sprintf_s(out,key==&extraLock||key==&engineInertia?"+%d%%":"%d%%",v);
}
}
inline pages::Navigation navigation;
inline bool padHints=false;
extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace menuBanner {
constexpr int W=864,H=320;
inline int image=-1;
inline bool tried=false;
inline bool load(){
 if(tried)return image>=0;
 tried=true;
 auto module=reinterpret_cast<HMODULE>(&__ImageBase);
 auto res=FindResourceW(module,MAKEINTRESOURCEW(301),MAKEINTRESOURCEW(10));
 if(res&&SizeofResource(module,res)==W*H*sizeof(uint32_t)){
  auto data=LoadResource(module,res);
  if(data)if(auto p=static_cast<const uint32_t*>(LockResource(data)))image=compat::texture(p,W,H);
 }
 logLine(image>=0?"[RealDriversMod] Header ready":"[RealDriversMod] Header text fallback");
 return image>=0;
}
inline void stop(){
 if(image>=0)releaseTexture(image);
 image=-1;tried=false;
}
}
namespace pauseUi {
constexpr U white=0xfafafaff,ink=0x101112ff,dim=0xced0d2ff,accent=0xffb52eff;
// Same place, width, row height and text sizes as Kerosene's menu.
constexpr float left=.030f,width=.250f,right=left+width,head=.035f,bannerHeight=width*(16.f/9)*menuBanner::H/menuBanner::W,top=head+bannerHeight+.043f,step=.0335f;
constexpr float rowText=.018f,noteText=.015f,smallText=.0135f;
inline void label(const char* text,float x,float y,float size,float maxWidth,U color,int align=0,int font=0){
 float measured=compat::textWidth(text,size,font);
 if(measured>maxWidth)size*=maxWidth/measured;
 drawTextFont(text,x,y,size,color,align,font);
}
inline void arrow(float x,float y,int d,U c){
 float v[]={x-d*.0018f,y-.0055f,x+d*.0018f,y,x-d*.0018f,y+.0055f};
 compat::poly(v,3,c);
}
// Breaks a text into lines at the spaces. Text that does not fit ends in the last line.
struct Lines{char text[4][128]{};int count=0;};
inline void wrap(const char* text,float size,float maxWidth,Lines& out){
 while(*text&&out.count<4){
  auto& line=out.text[out.count];
  int fits=0,used=0;
  for(;;){
   while(text[used]&&text[used]!=' ')++used;
   if(used>126)break;
   char probe[128];memcpy(probe,text,used);probe[used]=0;
   if(fits&&compat::textWidth(probe,size,0)>maxWidth)break;
   fits=used;
   if(!text[used])break;
   ++used;
  }
  if(!fits)fits=std::min(int(strlen(text)),126);
  memcpy(line,text,fits);line[fits]=0;++out.count;
  text+=fits;while(*text==' ')++text;
 }
}
struct View{
 int page,rows,first,cur;
 explicit View(const pages::Navigation& nav):page(nav.page),cur(nav.cursor()){
  int total=pages::rowsOf(page);
  rows=std::min(total,10);
  first=std::clamp(cur-rows/2,0,total-rows);
 }
};
inline void prompts(int id,bool first,float y){
 struct Prompt{const char* key;const char* action;};
 constexpr int most=6;
 Prompt items[most]{};
 int n=0;
 auto add=[&](Prompt p){if(n<most)items[n++]=p;};
 char menuKey[40];binds::label(binds::Menu,menuKey);
 bool folder=pages::folderId(id),keys=id>=pages::firstKey;
 if(wheelIn::learn.active())add({"BACKSPACE","Cancel"});
 else if(binds::capture>=0){
  add({binds::pad(binds::capture)?"VIEW / BACKSPACE":"BACKSPACE","Cancel"});
 }else{
  if(!keys)add({padHints?"D-PAD":"UP / DOWN","Navigate"});
  if(folder||keys)add({padHints?"A":"ENTER",keys?"Bind":"Open"});
  if(id>=pages::firstWheel&&wheelIn::analog(id-pages::firstWheel))add({padHints?"D-PAD L / R":"LEFT / RIGHT","Invert"});
  else if(!keys&&!folder)add({padHints?"D-PAD L / R":"LEFT / RIGHT","Adjust"});
  if(!folder&&!padHints){
   if(id<pages::firstWheel)add({"R","Reset"});
   else add({"DEL","Clear"});
   if(keys&&id<pages::firstWheel&&binds::optional(id-pages::firstKey))add({"DEL","Clear"});
  }
  add({padHints?"B":first?menuKey:"BACKSPACE",first?"Close":"Back"});
 }
 float sizes[most]{},keysW[most]{},total=0;
 for(int i=0;i<n;i++){
  keysW[i]=compat::textWidth(items[i].key,.0115f,3)+.008f;
  sizes[i]=keysW[i]+.004f+compat::textWidth(items[i].action,.0135f,0);
  total+=sizes[i];
 }
 float space=width-.024f,scale=std::min(1.f,(space-.008f*(n-1))/total);
 float gap=(space-scale*total)/std::max(1,n-1),x=left+.012f;
 for(int i=0;i<n;i++){
  float w=keysW[i]*scale;
  compat::gradient(x,y,w,.021f,white,white,0,.003f,0);
  drawTextFont(items[i].key,x+w*.5f,y+.0105f-.0074f*scale,.0115f*scale,ink,1,3);
  drawTextFont(items[i].action,x+w+.004f*scale,y+.0105f-.0088f*scale,.0135f*scale,white,0,0);
  x+=sizes[i]*scale+gap;
 }
}
}
// One axis as the car receives it: name, live bar, axis, tick box for Invert.
inline void axisRow(int item,const char* name,const char* value,float l,float r,float y,bool chosen,U fg){
 using namespace pauseUi;
 const auto& b=wheelIn::binds[item];
 const float cy=y+step*.5f,x=l+.060f,w=.064f,h=.010f;
 label(name,l,cy-.0112f,rowText,.057f,fg);
 drawRect(x,cy-h*.5f,w,h,chosen?0x10111238:0xffffff2e);
 const bool live=b.kind&&wheelIn::frame.find(b.device);
 const U fill=chosen?0xd77a00ff:accent;
 if(live){
  const float v=wheelIn::valueOf(b,wheelIn::frame,item==wheelIn::Steering);
  // Left on the wheel is left on the bar.
  if(item==wheelIn::Steering)drawRect(v>0?x+w*.5f*(1-v):x+w*.5f,cy-h*.5f,w*.5f*fabsf(v),h,fill);
  else drawRect(x,cy-h*.5f,w*v,h,fill);
 }
 if(item==wheelIn::Steering)drawRect(x+w*.5f-.0005f,cy-h*.5f-.002f,.001f,h+.004f,chosen?ink:dim);
 label(value,r-.036f,cy-.0106f,.017f,.060f,fg,2);
 label("INV",r-.012f,cy-.0072f,.0115f,.020f,chosen?ink:dim,2,3);
 constexpr float bw=.008f,bh=bw*16/9,t=.001f;
 const float bx=r-bw,by=cy-bh*.5f;
 const U edge=b.kind?chosen?ink:white:chosen?0x10111260:0xffffff50;
 drawRect(bx,by,bw,t*16/9,edge);drawRect(bx,by+bh-t*16/9,bw,t*16/9,edge);
 drawRect(bx,by,t,bh,edge);drawRect(bx+bw-t,by,t,bh,edge);
 if(b.kind&&b.invert)drawRect(bx+.0022f,by+.0039f,bw-.0044f,bh-.0078f,fill);
}
// Next to the menu on the binding pages: every device with its number, and what it does right now.
// The motor is open. Says what is still missing until it pulls.
inline const char* readyText(bool assigned,bool steers){
 if(!assigned)return "Motor ready, assign Steering";
 if(!steers)return "Connected, force feedback ready";
 if(!ffbStrength)return "Motor ready, Force Feedback is 0%";
 if(!wheelIn::drive.active)return "Motor ready, turn the wheel to drive";
 return "Connected, force feedback ready";
}
inline void troubleText(wheelIn::Reading::Trouble t,long error,bool steers,char(&out)[60]){
 using R=wheelIn::Reading;
 if(t==R::Busy)strcpy_s(out,"Motor is in use by another program");
 else if(t==R::Failed)sprintf_s(out,"Force feedback error %08lX",static_cast<unsigned long>(error));
 // Pedals and shifters have no motor, only the wheel needs one.
 else if(t==R::NoDriver&&steers)strcpy_s(out,"No force feedback, check wheel driver");
 else strcpy_s(out,"Connected");
}
inline void devicePanel(int id,float y0){
 using namespace pauseUi;
 using namespace wheelIn;
 constexpr float x=right+.008f,w=.210f,line=.043f,header=.038f,pad=.010f;
 const auto now=GetTickCount64();
 const Bind* chosen=id>=pages::firstWheel?&wheelIn::binds[id-pages::firstWheel]:nullptr;
 int shown[Devices::most],n=0;
 for(int i=0;i<devices.count&&n<9;++i){
  bool used=frame.find(devices.list[i].key)!=nullptr;
  for(const auto& b:wheelIn::binds)used=used||(b.kind&&!strcmp(b.device,devices.list[i].key));
  if(used)shown[n++]=i;
 }
 const float height=header+line*n+.030f;
 compat::blur(x,y0,w,height,.004f,0x00000000);
 drawRect(x,y0,w,height,0x0e0e0fe6);
 drawRect(x,y0,w,.003f,accent);
 drawTextFont("CONNECTED DEVICES",x+pad,y0+.012f,.0155f,white,0,3);
 float y=y0+header;
 for(int k=0;k<n;++k,y+=line){
  const auto& d=devices.list[shown[k]];
  const Reading* live=frame.find(d.key);
  const bool mine=chosen&&chosen->kind&&!strcmp(chosen->device,d.key);
  drawRect(x,y,w,line-.002f,mine?0xffb52e38:0x07090bb0);
  char text[40];sprintf_s(text,"#%d",shown[k]+1);
  drawRect(x+.006f,y+.007f,.017f,.027f,live?accent:0x5a5c60ff);
  drawTextFont(text,x+.0145f,y+.0115f,.0165f,ink,1,3);
  label(d.name,x+.029f,y+.003f,.0165f,w-.037f,live?white:dim);
  char doing[40]="";
  if(live)activity(d,*live,now,doing);
  if(*doing)label(doing,x+.029f,y+.021f,smallText,w-.037f,accent);
  else{
   // Any copy of the same base may hold the motor.
   bool force=live&&live->force;
   for(int i=0;live&&i<frame.count;++i)force=force||(frame.device[i].force&&!strncmp(frame.device[i].key,d.key,9));
   const auto& steer=wheelIn::binds[Steering];
   const bool steers=steer.kind&&!strcmp(steer.device,d.key);
   char state[60];troubleText(force||!live?Reading::None:live->trouble,live?live->error:0,steers,state);
   label(!live?"Not connected":force?readyText(steer.kind!=0,steer.kind&&!strncmp(steer.device,d.key,9)):state,x+.029f,y+.021f,smallText,w-.037f,live&&!force&&strcmp(state,"Connected")?accent:dim);
  }
 }
 // One line below the list, or the only line without any device.
 label(!wheelEnabled?"Wheel Input is switched off.":n?"Move an axis or press a button to find its device.":"No wheel, pedals or shifter detected.",
       x+pad,y+.005f,smallText,w-2*pad,dim);
}
// Next to Main Settings: what switches between manual and automatic right now. Only shown
// here, Keybindings and Wheel Bindings change it.
inline void modePanel(float y0){
 using namespace pauseUi;
 constexpr float x=right+.008f,w=.210f,header=.038f,pad=.010f,noteLine=.0165f;
 Lines notes;
 wrap("Change them in Keybindings and Wheel Bindings. Paddles and the gear lever also switch to manual.",smallText,w-2*pad,notes);
 const float height=header+3*step+notes.count*noteLine+.012f;
 compat::blur(x,y0,w,height,.004f,0x00000000);
 drawRect(x,y0,w,height,0x0e0e0fe6);
 drawRect(x,y0,w,.003f,accent);
 drawTextFont("MANUAL / AUTOMATIC",x+pad,y0+.012f,.0155f,white,0,3);
 char value[3][40];
 binds::describe(binds::Toggle,binds::key(binds::Toggle),value[0]);
 binds::describe(binds::PadToggle,binds::key(binds::PadToggle),value[1]);
 wheelIn::place(wheelIn::binds[wheelIn::ManualMode],value[2]);
 if(wheelIn::hats()&&!wheelIn::binds[wheelIn::ManualMode].kind&&(binds::button(binds::PadToggle)&0xF))strcpy_s(value[2],value[1]);
 const char* source[]={"Keyboard","Controller","Wheel"};
 float y=y0+header;
 for(int i=0;i<3;++i,y+=step){
  drawRect(x,y,w,step-.001f,0x07090bb0);
  label(source[i],x+pad,y+step*.5f-.0112f,.017f,.070f,dim);
  label(value[i],x+w-pad,y+step*.5f-.0112f,.017f,.110f,white,2);
 }
 for(int i=0;i<notes.count;++i)drawTextFont(notes.text[i],x+pad,y+.005f+noteLine*i,smallText,dim,0,0);
}
// Next to the gears: engine speed over road speed, and how fast each gear goes.
inline void gearPanel(int id,float y0,float aspect){
 using namespace pauseUi;
 const auto& g=gearView;
 if(!g.chart())return;
 constexpr float x=right+.008f,w=.300f,pad=.010f,header=.038f,plotH=.200f,line=.0215f;
 constexpr U grid=0xffffff1e,ghost=0xffffff66,curve=0xffffffe0;
 const float unit=hudMph?.6213712f:1.f;
 const char* name=hudMph?"mph":"km/h";
 const int chosen=id>=opt::GearR&&id<=opt::Gear10?id-opt::GearR:-1;
 float now[gearSet::slots]{},old[gearSet::slots]{},fastest=0;
 bool changed=false;
 for(int s=0;s<=g.forward;++s){
  if(!g.stock[s])continue;
  now[s]=gearSet::kmh(g.top,g.now[s],g.finalNow,g.radius)*unit;
  old[s]=gearSet::kmh(g.top,g.stock[s],g.finalStock,g.radius)*unit;
  if(s){fastest=std::max({fastest,now[s],old[s]});changed=changed||fabsf(now[s]-old[s])>.05f;}
 }
 if(!(fastest>1&&fastest<5000))return;
 const int rows=g.forward+int(g.reverse);
 Lines notes;
 wrap(changed?"Speed at maximum RPM, without air drag. Gray is the original.":"Speed at maximum RPM, without air drag.",smallText,w-2*pad,notes);
 constexpr float noteLine=.0165f;
 const float px=x+.024f,pw=w-.024f-.014f,py=y0+header+.020f,table=py+plotH+.030f;
 const float height=table-y0+.020f+rows*line+.006f+notes.count*noteLine+.008f;
 compat::blur(x,y0,w,height,.004f,0x00000000);
 drawRect(x,y0,w,height,0x0e0e0fe6);
 drawRect(x,y0,w,.003f,accent);
 drawTextFont("GEAR SPEEDS",x+pad,y0+.012f,.0155f,white,0,3);
 char text[48];sprintf_s(text,"RPM x1000  /  %s",name);
 drawTextFont(text,x+w-pad,y0+.0135f,.0125f,dim,2,3);
 const float scale=fastest*1.04f,maxRpm=g.top*9.5492966f;
 auto atX=[&](float speed){return px+pw*std::clamp(speed/scale,0.f,1.f);};
 auto atY=[&](float rpm){return py+plotH*(1-std::clamp(rpm/maxRpm,0.f,1.f));};
 auto stroke=[&](float x1,float y1,float x2,float y2,float t,U c){
  const float dx=(x2-x1)*aspect,dy=y2-y1,len=std::hypot(dx,dy);
  if(len<.0005f)return;
  if(compat::line(x1,y1,x2,y2,t,c))return;
  const float ox=-dy/len*t*.5f/aspect,oy=dx/len*t*.5f;
  const float v[]={x1+ox,y1+oy,x2+ox,y2+oy,x2-ox,y2-oy,x1-ox,y1-oy};
  compat::poly(v,4,c);
 };
 drawRect(px,py,pw,plotH,0x07090bb0);
 for(int r=0;r<=int(maxRpm);r+=2000){
  drawRect(px,atY(float(r))-.0005f,pw,.001f,grid);
  sprintf_s(text,"%d",r/1000);drawTextFont(text,px-.004f,atY(float(r))-.0075f,.0125f,dim,2,3);
 }
 int each=100;
 for(int s:{10,20,25,50,100})if(scale/s<=7){each=s;break;}
 for(int s=0;s<scale;s+=each){
  drawRect(atX(float(s))-.0003f,py,.0006f,plotH,grid);
  sprintf_s(text,"%d",s);drawTextFont(text,atX(float(s)),py+plotH+.006f,.0125f,dim,1,3);
 }
 // Each gear begins where the one before reaches maximum RPM.
 auto saw=[&](const float* v,U c,float t){
  float from=0;
  for(int s=1;s<=g.forward;++s){
   if(v[s]<=0)continue;
   const float low=std::min(1.f,from/v[s])*maxRpm;
   if(from>0)stroke(atX(from),atY(maxRpm),atX(from),atY(low),t*.6f,c);
   stroke(atX(from),atY(low),atX(v[s]),atY(maxRpm),t,c);
   from=v[s];
  }
 };
 if(changed)saw(old,ghost,.0015f);
 saw(now,curve,.0025f);
 if(chosen>0&&chosen<=g.forward)stroke(px,py+plotH,atX(now[chosen]),atY(maxRpm),.0045f,accent);
 float last=-1;
 for(int pass=0;pass<2;++pass)for(int s=1;s<=g.forward;++s){
  // The selected gear always gets its number, the others where there is room.
  if((s==chosen)!=(pass==0))continue;
  const float at=atX(now[s]);
  if(pass&&((last>=0&&at-last<.009f)||(chosen>0&&chosen<=g.forward&&fabsf(at-atX(now[chosen]))<.009f)))continue;
  sprintf_s(text,"%d",s);drawTextFont(text,at,py-.0185f,.0150f,s==chosen?accent:white,1,3);
  if(pass)last=at;
 }
 if(g.engine>0&&g.speed>1){
  const float cx=atX(g.speed*unit),cy=atY(g.engine*9.5492966f),h=.005f;
  const float v[]={cx-h/aspect,cy,cx,cy-h,cx+h/aspect,cy,cx,cy+h};
  compat::poly(v,4,accent);
 }
 const float c1=x+pad,c2=x+.095f,c3=x+.180f,c4=x+w-pad;
 float y=table;
 drawTextFont("GEAR",c1,y,.0120f,dim,0,3);drawTextFont("RATIO",c2,y,.0120f,dim,2,3);
 sprintf_s(text,"TOP %s",hudMph?"MPH":"KM/H");drawTextFont(text,c3,y,.0120f,dim,2,3);
 if(changed)drawTextFont("ORIGINAL",c4,y,.0120f,dim,2,3);
 y+=.018f;
 for(int k=0;k<rows;++k,y+=line){
  const int s=k<g.forward?k+1:0;
  const bool mine=s==chosen;
  drawRect(x,y,w,line-.001f,mine?0xffb52e38:0x07090bb0);
  const float ty=y+.0025f;
  if(s)sprintf_s(text,"%d",s);else strcpy_s(text,"R");
  drawTextFont(text,c1,ty,.0145f,mine?accent:white,0,3);
  sprintf_s(text,"%.2f",g.now[s]);drawTextFont(text,c2,ty,.0145f,white,2,3);
  sprintf_s(text,"%.0f",now[s]);drawTextFont(text,c3,ty,.0145f,white,2,3);
  if(changed){sprintf_s(text,"%.0f",old[s]);drawTextFont(text,c4,ty,.0145f,dim,2,3);}
 }
 for(int i=0;i<notes.count;++i)drawTextFont(notes.text[i],x+pad,y+.006f+noteLine*i,smallText,dim,0,0);
}
inline void paint(){
 using namespace pages;
 using namespace pauseUi;
 const View v(navigation);
 const auto& list=sections[v.page];
 const int id=navigation.item();
 const bool home=v.page==Main;
 constexpr float y0=head,l=left+.012f,r=right-.012f,noteLine=.0185f;
 const bool photo=menuBanner::load();
 float aspect=16.f/9;
#ifndef RDM_MENU_PREVIEW
 RECT client{};
 if(GetClientRect(GetForegroundWindow(),&client)&&client.right>0&&client.bottom>0)
  aspect=float(client.right)/client.bottom;
#endif
 const float h=photo?std::min(bannerHeight,width*aspect*menuBanner::H/menuBanner::W):0.f;
 const float titleY=y0+h,topY=titleY+.043f;
 float bottom=topY+v.rows*step;
 // What a setting does always stays readable, its current state comes below in color.
 const char* note=hint(id);
 const char* about=id>=modeRow&&id<count?settings[id-modeRow].description:nullptr;
 Lines aboutLines,noteLines;
 if(about&&strcmp(about,note))wrap(about,noteText,r-l,aboutLines);
 wrap(note,noteText,r-l,noteLines);
 const float text=noteLine*(aboutLines.count+noteLines.count),foot=text+.052f;
 if(showsDevices(Page(v.page)))devicePanel(id,y0);
 if(v.page==MainSettings)modePanel(y0);
 if(v.page==GearPage||id==opt::FinalDrive||id==folder(GearPage))gearPanel(id,y0,aspect);
 compat::blur(left,y0,width,bottom+.003f+foot-y0,.004f,0x00000000);
 if(photo){
  float w=std::min(width,h*menuBanner::W/menuBanner::H/aspect);
  if(w<width)drawRect(left,y0,width,h,0x080b0fff);
  drawImage(menuBanner::image,left+(width-w)*.5f,y0,w,h,1.f);
  const float vx=left+(width+w)*.5f-.003f,vy=titleY-.018f;
  drawTextFont("v" ADDON_VERSION,vx+.0006f,vy+.001f,.013f,0x000000ff,2,3);
  drawTextFont("v" ADDON_VERSION,vx,vy,.013f,0xfffffff0,2,3);
 }
 compat::gradient(left,titleY,width,.042f,0x1d1912fa,0x0e0e0ff7,1,0,0);
 drawRect(left,titleY,width,.002f,accent);
 char title[128]{};
 const char* parent=home?(photo?"":"REAL DRIVER'S MOD"):list.parent==Main?"":sections[list.parent].title;
 if(*parent)sprintf_s(title,"%s  /  %s",parent,list.title);
 else strcpy_s(title,list.title);
 label(title,l,titleY+.007f,.022f,width-.069f,white,0,2);
 char idx[24];sprintf_s(idx,"%02d / %02d",v.cur+1,rowsOf(v.page));
 drawTextFont(idx,r,titleY+.012f,.0145f,dim,2,3);
 for(int n=0;n<v.rows;n++){
  int k=n+v.first,i=rowAt(v.page,k);
  bool chosen=k==v.cur,wheel=i>=firstWheel,binding=i>=firstKey;
  bool locked=i<modeRow&&(!active.valid()||!axes[i].readable||axes[i].list.empty());
  float y=topY+step*n,cy=y+step*.5f;
  U fg=chosen?ink:locked?dim:white;
  drawRect(left,y,width,step,chosen?white:0x07090bdc);
  if(!chosen)drawRect(left,y+step-.001f,width,.001f,0xffffff1c);
  if(folderId(i)){
   const auto& sub=sections[i-count+1];
   label(sub.title,l,cy-.0118f,rowText,width-.06f,fg);
   float x=r-.003f;
   float chevron[]={x-.0017f,cy-.0066f,x+.0024f,cy,x-.0017f,cy+.0066f,x-.003f,cy+.005f,x,cy,x-.003f,cy-.005f};
   compat::poly(chevron,6,chosen?ink:dim);
   continue;
  }
  const char* name=wheel?wheelIn::slots[i-firstWheel].title:binding?binds::slots[i-firstKey].title:axes[i].name;
  if(i==opt::RecoverPower&&binds::button(binds::PadClutch)!=XINPUT_GAMEPAD_LEFT_SHOULDER)name="Release Boost";
  if(wheel&&wheelIn::analog(i-firstWheel)){
   char bound[40];format(i,bound);
   axisRow(i-firstWheel,name,bound,l,r,y,chosen,fg);
   continue;
  }
  bool slider=chosen&&i>=modeRow&&i<count&&settings[i-modeRow].high-settings[i-modeRow].low>3;
  if(slider)cy-=.003f;
  const bool tag=binding&&!wheel;
  float textY=cy-.0118f;
  label(name,l,textY,rowText,tag?.092f:r-l-.08f,fg);
  if(tag)label(binds::pad(i-firstKey)?"Controller":"Keyboard",l+.098f,cy-.0085f,smallText,.045f,chosen?ink:dim,0,3);
  if(slider){
   auto& set=settings[i-modeRow];
   float f=std::clamp(float(*set.value-set.low)/(set.high-set.low),0.f,1.f);
   constexpr float span=r-l;
   float bar=y+step-.0055f;
   drawRect(l,bar-.00125f,span,.0025f,0x10111238);
   if(f>0)drawRect(l,bar-.00125f,span*f,.0025f,0xd77a00ff);
   drawRect(l+(span-.0022f)*f,bar-.0035f,.0022f,.007f,ink);
  }
  char value[40];format(i,value);
  if(binding||locked)label(value,r,textY,rowText,.078f,fg,2);
  else{
   arrow(r-.071f,cy,-1,chosen?ink:dim);
   arrow(r-.001f,cy,1,chosen?ink:dim);
   label(value,r-.036f,textY,rowText,.060f,fg,1);
  }
 }
 if(const int all=rowsOf(v.page);v.rows<all){
  float unit=step*v.rows/all;
  drawRect(right-.002f,topY,.002f,v.rows*step,0x00000080);
  drawRect(right-.002f,topY+unit*v.first,.002f,unit*v.rows,accent);
 }
 drawRect(left,bottom+.003f,width,foot,0x080b0ff0);
 float y=bottom+.010f;
 for(int i=0;i<aboutLines.count;++i,y+=noteLine)drawTextFont(aboutLines.text[i],l,y,noteText,dim,0,0);
 for(int i=0;i<noteLines.count;++i,y+=noteLine)drawTextFont(noteLines.text[i],l,y,noteText,aboutLines.count?accent:dim,0,0);
 y+=.007f;
 drawRect(l,y,r-l,.001f,0xffffff40);
 prompts(id,home,y+.009f);
}
