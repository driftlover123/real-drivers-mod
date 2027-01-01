#pragma once
#include <Xinput.h>
#include <cwchar>
namespace binds {
enum Action { Menu,Toggle,Down,Up,Clutch,PadToggle,PadDown,PadUp,PadClutch,PageDown,PageUp,NumDown,NumUp,Size };
struct Slot {const char* title;int initial;};
constexpr Slot slots[]={
 {"Open Menu",VK_HOME},{"Manual Mode",'X'},{"Downshift",'Q'},{"Upshift",'E'},{"Clutch",0},
 {"Manual Mode",XINPUT_GAMEPAD_DPAD_DOWN},{"Downshift",XINPUT_GAMEPAD_X},
 {"Upshift",XINPUT_GAMEPAD_B},{"Clutch",XINPUT_GAMEPAD_LEFT_SHOULDER},
 {"Downshift Alt 1",VK_NEXT},{"Upshift Alt 1",VK_PRIOR},{"Downshift Alt 2",VK_SUBTRACT},{"Upshift Alt 2",VK_ADD}
};
static_assert(std::size(slots)==Size);
constexpr bool pad(int i){return i>=PadToggle&&i<=PadClutch;}
struct Button {WORD bit;U game;const char* label;};
constexpr Button pads[]={
 {XINPUT_GAMEPAD_X,0x10,"X"},{XINPUT_GAMEPAD_B,8,"B"},{XINPUT_GAMEPAD_Y,0x20,"Y"},
 {XINPUT_GAMEPAD_LEFT_SHOULDER,0x400,"LB"},{XINPUT_GAMEPAD_RIGHT_SHOULDER,0x800,"RB"},
 {XINPUT_GAMEPAD_LEFT_THUMB,0x1000,"LS"},
 {XINPUT_GAMEPAD_DPAD_UP,0x40,"D-Pad Up"},{XINPUT_GAMEPAD_DPAD_DOWN,0x80,"D-Pad Down"},
 {XINPUT_GAMEPAD_DPAD_LEFT,0x100,"D-Pad Left"},{XINPUT_GAMEPAD_DPAD_RIGHT,0x200,"D-Pad Right"}
};
inline bool optional(int i){return i==Clutch||i==PadToggle||i>=PageDown;}
inline bool supported(int i,int k){
 if(i<0||i>=Size)return false;
 if(!k)return optional(i);
 if(pad(i)){for(auto p:pads)if(p.bit==k)return true;return false;}
 if(k>='A'&&k<='Z')return k!='W'&&k!='A'&&k!='S'&&k!='D'&&k!='R';
 return (k>='0'&&k<='9')||(k>=VK_F1&&k<=VK_F12&&k!=VK_F4)||
  k==VK_HOME||k==VK_END||k==VK_PRIOR||k==VK_NEXT||k==VK_ADD||k==VK_SUBTRACT||
  k==VK_MULTIPLY||k==VK_DIVIDE||k==VK_SHIFT||k==VK_CONTROL||k==VK_TAB||
  (k>=VK_NUMPAD0&&k<=VK_NUMPAD9&&k!=VK_NUMPAD2&&k!=VK_NUMPAD4&&k!=VK_NUMPAD6&&k!=VK_NUMPAD8);
}
struct Map{
 int code[Size]{};
 Map(){for(int i=0;i<Size;++i)code[i]=slots[i].initial;}
 bool valid()const{
  for(int i=0;i<Size;++i){
   if(!supported(i,code[i]))return false;
   for(int j=0;j<i;++j)if(pad(j)==pad(i)&&code[i]&&code[i]==code[j])return false;
  }
  return true;
 }
 bool assign(int i,int k){
  if(!supported(i,k))return false;
  for(int j=0;j<Size;++j)if(j!=i&&k&&pad(j)==pad(i)&&code[j]==k){
   if(!supported(j,code[i]))return false;
   code[j]=code[i];break;
  }
  code[i]=k;return true;
 }
};
inline Map current;
inline int capture=-1;
inline const char* message="";
inline int key(Action a){return current.code[a];}
inline WORD button(Action a){return WORD(key(a));}
inline U game(Action a){for(auto p:pads)if(p.bit==key(a))return p.game;return 0;}
inline int normalize(int k){
 if(k==VK_LSHIFT||k==VK_RSHIFT)return VK_SHIFT;
 if(k==VK_LCONTROL||k==VK_RCONTROL)return VK_CONTROL;
 return k;
}
inline void describe(int i,int k,char (&out)[40]){
 if(pad(i)){for(auto p:pads)if(k==p.bit){strcpy_s(out,p.label);return;}}
 if(k>='0'&&k<='Z')sprintf_s(out,"%c",k);
 else if(k>=VK_F1&&k<=VK_F12)sprintf_s(out,"F%d",k-VK_F1+1);
 else if(k>=VK_NUMPAD0&&k<=VK_NUMPAD9)sprintf_s(out,"Num %d",k-VK_NUMPAD0);
 else strcpy_s(out,k==VK_HOME?"Home":k==VK_END?"End":k==VK_PRIOR?"Page Up":k==VK_NEXT?"Page Down":
  k==VK_ADD?"Num +":k==VK_SUBTRACT?"Num -":k==VK_MULTIPLY?"Num *":k==VK_DIVIDE?"Num /":
  k==VK_SHIFT?"Shift":k==VK_CONTROL?"Ctrl":k==VK_TAB?"Tab":"Unbound");
}
inline void label(int i,char (&out)[40]){
 if(capture==i)strcpy_s(out,pad(i)?"Press button":"Press key");
 else describe(i,current.code[i],out);
}
inline wchar_t path[1024]{};
// Names in the file, same order as Action. Players edit these by hand.
constexpr const wchar_t* fileNames[]={
 L"OpenMenu",L"ManualMode",L"Downshift",L"Upshift",L"Clutch",
 L"PadManualMode",L"PadDownshift",L"PadUpshift",L"PadClutch",
 L"DownshiftAlt1",L"UpshiftAlt1",L"DownshiftAlt2",L"UpshiftAlt2"
};
static_assert(std::size(fileNames)==Size);
// Upper and lower case, spaces and underscores do not matter.
inline void simplify(const wchar_t* from,char (&out)[40]){
 int n=0;
 for(;*from&&n<39;++from)if(*from!=L' '&&*from!=L'_'&&*from!=L'\t')out[n++]=*from<128?char(tolower(int(*from))):'?';
 out[n]=0;
}
// Returns -1 for a value this action cannot use.
inline int parse(int i,const wchar_t* text){
 char want[40];simplify(text,want);
 if(!*want||!strcmp(want,"unbound")||!strcmp(want,"none"))return optional(i)?0:-1;
 if(!strcmp(want,"pos1"))strcpy_s(want,"home");
 for(int k=1;k<(pad(i)?0x10000:256);++k)if(supported(i,k)){
  char name[40],have[40];wchar_t wide[40]{};
  describe(i,k,name);
  for(int n=0;name[n];++n)wide[n]=wchar_t(name[n]);
  simplify(wide,have);
  if(!strcmp(want,have))return k;
 }
 return -1;
}
// Two actions with one input: the first in the list keeps it. The other one
// goes back to its default or takes a default that became free.
inline bool resolve(Map& map){
 for(int i=0;i<Size;++i){
  auto taken=[&](int k){
   for(int j=0;j<Size;++j)if(j!=i&&k&&pad(j)==pad(i)&&map.code[j]==k)return true;
   return false;
  };
  bool twice=false;
  for(int j=0;j<i;++j)twice=twice||(map.code[i]&&pad(j)==pad(i)&&map.code[j]==map.code[i]);
  if(!twice)continue;
  int next=!taken(slots[i].initial)?slots[i].initial:0;
  if(!next&&!optional(i))for(auto& s:slots)if(!next&&supported(i,s.initial)&&!taken(s.initial))next=s.initial;
  map.code[i]=next;
 }
 return map.valid();
}
inline bool save(){
 if(!path[0])return false;
 bool ok=true;
 for(int i=0;i<Size;++i){
  char name[40];wchar_t wide[40]{};
  describe(i,current.code[i],name);
  for(int n=0;name[n];++n)wide[n]=wchar_t(name[n]);
  ok=WritePrivateProfileStringW(L"Controls",fileNames[i],wide,path)&&ok;
 }
 // Up to 0.13.0 all keys were one line of numbers.
 if(ok)WritePrivateProfileStringW(L"Controls",L"BindingsV1",nullptr,path);
 return ok;
}
inline Map readNumbers(){
 wchar_t line[256]{};
 Map temp;
 if(!GetPrivateProfileStringW(L"Controls",L"BindingsV1",L"",line,256,path))return temp;
 wchar_t* p=line;
 for(int& v:temp.code){wchar_t* end=nullptr;long k=wcstol(p,&end,10);if(p==end)return {};v=k;p=end;}
 return temp.valid()?temp:Map{};
}
// Returns true when the file does not show what is really in use.
inline bool readSettings(){
 Map old=readNumbers(),temp=old;
 bool repair=false;
 for(int i=0;i<Size;++i){
  wchar_t text[40]{};
  GetPrivateProfileStringW(L"Controls",fileNames[i],L"?",text,40,path);
  if(!wcscmp(text,L"?")){repair=true;continue;}
  int k=parse(i,text);
  if(k<0){
   k=slots[i].initial;repair=true;
   char line[120];sprintf_s(line,"[RealDriversMod] Key setting %ls not usable, default restored",fileNames[i]);logLine(line);
  }
  temp.code[i]=k;
 }
 if(!temp.valid()){
  repair=true;
  logLine("[RealDriversMod] Two actions shared one input, bindings adjusted");
  if(!resolve(temp))temp=old;
 }
 current=temp;
 return repair;
}
// Notes for players. Only for a new file, the profile functions keep them.
inline void writeHelp(){
 HANDLE f=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(f==INVALID_HANDLE_VALUE)return;
 constexpr char text[]=
  "; Real Driver's Mod. Close the game before editing this file.\r\n"
  "; OpenMenu is the key that opens the menu, for example OpenMenu=F7\r\n"
  "; Keys: letters except W A S D R, 0 to 9, F1 to F12 except F4, Home, End, Page Up,\r\n"
  "; Page Down, Tab, Shift, Ctrl, Num 0, 1, 3, 5, 7, 9, Num +, Num -, Num *, Num /\r\n"
  "; Pad entries: X, B, Y, LB, RB, LS, D-Pad Up, D-Pad Down, D-Pad Left, D-Pad Right\r\n"
  "; Clutch, PadManualMode and the Alt keys can be Unbound.\r\n";
 DWORD done=0;WriteFile(f,text,sizeof text-1,&done,nullptr);CloseHandle(f);
}
// Folder of ViceHook.log, the mod's files are beside it. False if it is unknown.
inline bool folder(wchar_t (&out)[1024]){
 char logPath[1024]{};
 int n=getLogPath(logPath,sizeof logPath);
 if(n<=0||n>=int(sizeof logPath)||!MultiByteToWideChar(CP_UTF8,0,logPath,-1,out,960)){out[0]=0;return false;}
 auto slash=wcsrchr(out,L'\\');
 if(!slash){out[0]=0;return false;}
 slash[1]=0;return true;
}
// Up to 0.21.0 the mod was called AutoTuningPlus. Both files together would run twice.
inline bool oldCopy(){
 wchar_t old[1024];
 if(!folder(old))return false;
 wcscat_s(old,L"AutoTuningPlus.asi");
 return GetFileAttributesW(old)!=INVALID_FILE_ATTRIBUTES;
}
// The settings of an older version get the new name once. Each move fails harmlessly
// when the new file exists.
inline void adopt(){
 wchar_t old[1024];
 for(const wchar_t* name:{L"AutoTuningPlus.ini",L"AutoTuningPlus.keys.ini"}){ // keys: up to 0.11.0
  wcscpy_s(old,path);*(wcsrchr(old,L'\\')+1)=0;wcscat_s(old,name);
  MoveFileW(old,path);
 }
}
inline void load(){
 if(!folder(path))return;
 wcscat_s(path,L"RealDriversMod.ini");
 adopt();
 writeHelp();
 if(readSettings())save();
}
inline bool change(int i,int k){
 if(!current.assign(i,k)){message="Reserved or in use. Try another input.";return false;}
 capture=-1;
 message=save()?"Binding saved.":"Changed for this session. Could not save.";
 return true;
}
}
