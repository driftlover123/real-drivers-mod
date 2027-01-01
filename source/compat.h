#pragma once
// Every launcher ships its own ViceHook. Windows refuses the whole mod when one
// imported function is missing there, so anything newer than ViceHook 0.12 is
// looked up while running and has a substitute.
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
// Tests and the menu preview put their own functions here.
#ifndef COMPAT_LOOKUP
#define COMPAT_LOOKUP(name) GetProcAddress(GetModuleHandleW(L"ViceHook.dll"),name)
#endif
namespace compat {
template<class F> inline F find(const char* name){
 return reinterpret_cast<F>(reinterpret_cast<void*>(COMPAT_LOOKUP(name)));
}
// Without it another menu that owns the input is only noticed by the other
// checks in game_ui.h.
inline int inputOwner(char* name,int cap){
 static const auto f=find<int(*)(char*,int)>("inputOwnerTop");
 return f?f(name,cap):0;
}
inline BOOL phoneOpen(){
 static const auto f=find<BOOL(*)()>("phoneScreenOpen");
 return f?f():FALSE;
}
inline void blur(float x,float y,float w,float h,float strength,uint32_t tint){
 static const auto f=find<void(*)(float,float,float,float,float,uint32_t)>("drawBlur");
 if(f)f(x,y,w,h,strength,tint);
}
inline uint32_t middle(uint32_t a,uint32_t b){
 uint32_t c=0;
 for(int s=0;s<32;s+=8)c|=(((a>>s&255)+(b>>s&255))/2)<<s;
 return c;
}
inline void gradient(float x,float y,float w,float h,uint32_t from,uint32_t to,int across,float radius,float line){
 static const auto f=find<void(*)(float,float,float,float,uint32_t,uint32_t,int,float,float)>("drawGradient");
 if(f)f(x,y,w,h,from,to,across,radius,line);
 else drawRect(x,y,w,h,middle(from,to));
}
inline float textWidth(const char* text,float size,int font){
 static const auto f=find<float(*)(const char*,float,int)>("getTextWidthFont");
 return f?f(text,size,font):getTextWidth(text,size);
}
inline int texture(const uint32_t* pixels,int w,int h){
 static const auto f=find<int(*)(const uint32_t*,int,int)>("createTextureFromPixels");
 return f?f(pixels,w,h):-1;
}
// A picture with many parts. Before ViceHook 0.19 a part cannot be drawn on its
// own, then every part becomes a small picture the first time it is needed.
struct Sheet {
 struct Piece {int x,y,w,h,id;};
 int whole=-1,width=0,height=0;
 std::vector<uint32_t> pixels;
 std::vector<Piece> pieces;
};
using DrawPart=void(*)(int,float,float,float,float,float,float,float,float,float);
inline DrawPart partDrawer(){static const auto f=find<DrawPart>("drawImagePart");return f;}
inline std::vector<uint32_t> cut(const Sheet& s,int x,int y,int w,int h){
 std::vector<uint32_t> out(size_t(w)*h);
 for(int row=0;row<h;++row)if(y+row>=0&&y+row<s.height)
  for(int col=0;col<w;++col)if(x+col>=0&&x+col<s.width)out[size_t(row)*w+col]=s.pixels[size_t(y+row)*s.width+x+col];
 return out;
}
inline void clear(Sheet& s){
 if(s.whole>=0)releaseTexture(s.whole);
 for(auto& p:s.pieces)if(p.id>=0)releaseTexture(p.id);
 s=Sheet{};
}
inline bool make(Sheet& s,std::vector<uint32_t>&& pixels,int w,int h){
 clear(s);
 s.width=w;s.height=h;
 if(partDrawer())return (s.whole=texture(pixels.data(),w,h))>=0;
 if(!find<void*>("createTextureFromPixels"))return false;
 s.pixels=std::move(pixels);
 return true;
}
inline void part(Sheet& s,int u,int v,int w,int h,float x,float y,float dw,float dh){
 if(s.whole>=0){partDrawer()(s.whole,float(u),float(v),float(w),float(h),x,y,dw,dh,1.f);return;}
 if(s.pixels.empty())return;
 for(auto& p:s.pieces)if(p.x==u&&p.y==v&&p.w==w&&p.h==h){if(p.id>=0)drawImage(p.id,x,y,dw,dh,1.f);return;}
 const int id=texture(cut(s,u,v,w,h).data(),w,h);
 s.pieces.push_back({u,v,w,h,id});
 if(id>=0)drawImage(id,x,y,dw,dh,1.f);
}
// The ViceHook built into WingVIn and PengVIn has drawImagePart and drawPoly but
// draws nothing for them: its overlay only knows whole pictures, rectangles,
// lines and text. Every other launcher keeps the normal way.
inline bool wingvin(const char* build,const char* layer){
 for(const char* text:{build,layer}){
  std::string s(text);
  for(char& c:s)if(c>='A'&&c<='Z')c+=32;
  if(s.find("wingvin")!=s.npos||s.find("pengvin")!=s.npos)return true;
 }
 return false;
}
inline bool wingvin(){
 static const bool only=[]{
  char layer[200]{},build[100]{};
  if(auto f=find<int(*)(char*,int)>("getLayerName"))f(layer,sizeof layer);
  if(auto f=find<int(*)(char*,int)>("getHookBuild"))f(build,sizeof build);
  layer[sizeof layer-1]=build[sizeof build-1]=0;
  return wingvin(build,layer);
 }();
 return only;
}
// A picture that changes: new pixels for the same id, or a new one when it is gone.
inline bool repaint(int& id,const uint32_t* pixels,int w,int h){
 static const auto f=find<BOOL(*)(int,const uint32_t*,int,int)>("setTexturePixels");
 if(id>=0&&f&&f(id,pixels,w,h))return true;
 if(id>=0)releaseTexture(id);
 return (id=texture(pixels,w,h))>=0;
}
// Calls row(x,y,width,height) for every strip of a filled polygon, holes of a bent one left out.
template<class Row> inline void strips(const float* xy,int n,float rowHeight,Row row){
 if(n<3||!(rowHeight>0))return;
 float top=xy[1],bottom=xy[1];
 for(int i=1;i<n;++i){top=std::min(top,xy[2*i+1]);bottom=std::max(bottom,xy[2*i+1]);}
 const int count=std::clamp(int((bottom-top)/rowHeight+.5f),1,400);
 const float h=(bottom-top)/count;
 for(int r=0;r<count;++r){
  const float y=top+(r+.5f)*h;
  float cut[16];int cuts=0;
  for(int i=0,j=n-1;i<n;j=i++){
   const float y1=xy[2*j+1],y2=xy[2*i+1];
   if((y1<=y)!=(y2<=y)&&cuts<16)cut[cuts++]=xy[2*j]+(y-y1)/(y2-y1)*(xy[2*i]-xy[2*j]);
  }
  std::sort(cut,cut+cuts);
  for(int c=0;c+1<cuts;c+=2)row(cut[c],top+r*h,cut[c+1]-cut[c],h);
 }
}
inline void poly(const float* xy,int n,uint32_t color){
 if(!wingvin()){drawPoly(xy,n,color);return;}
 RECT r{};float height=1080;
 if(GetClientRect(GetForegroundWindow(),&r)&&r.bottom>0)height=float(r.bottom);
 strips(xy,n,1/height,[&](float x,float y,float w,float h){drawRect(x,y,w,h,color);});
}
// False when the line has to be drawn as a polygon.
inline bool line(float x1,float y1,float x2,float y2,float width,uint32_t color){
 if(!wingvin())return false;
 static const auto f=find<void(*)(float,float,float,float,float,uint32_t)>("drawLine");
 if(f)f(x1,y1,x2,y2,width,color);
 return f!=nullptr;
}
// For the log: which launcher and ViceHook the player really has.
inline void describe(){
 char layer[200]="unknown",build[100]="unknown";
 if(auto f=find<int(*)(char*,int)>("getLayerName"))f(layer,sizeof layer);
 if(auto f=find<int(*)(char*,int)>("getHookBuild"))f(build,sizeof build);
 layer[sizeof layer-1]=build[sizeof build-1]=0;
 char line[420];sprintf_s(line,"[RealDriversMod] Launcher %s, ViceHook %s, Kerosene %s",layer,build,GetModuleHandleW(L"Kerosene.asi")?"yes":"no");
 logLine(line);
 std::string missing;
 for(const char* n:{"inputOwnerTop","phoneScreenOpen","drawBlur","drawGradient","getTextWidthFont","createTextureFromPixels","drawImagePart"})
  if(!find<void*>(n)){missing+=' ';missing+=n;}
 if(!missing.empty())logLine(("[RealDriversMod] Older ViceHook, using substitutes for:"+missing).c_str());
}
}
