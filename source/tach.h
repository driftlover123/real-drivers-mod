#pragma once
#include <objidl.h>
#pragma warning(push)
#pragma warning(disable:4459)
#include <gdiplus.h>
#pragma warning(pop)
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#pragma comment(lib,"gdiplus.lib")

namespace tach {
using namespace Gdiplus;
constexpr int W=512,H=490;
constexpr float X=256,Y=246,beginAngle=146,sweep=248;
constexpr unsigned ice=0xff62fff2,white=0xffeffaff,hot=0xffff405b;
inline int reading(float metersPerSecond,bool mph=false){
 if(!std::isfinite(metersPerSecond))return 0;
 return int(std::min(9999.f,std::fabs(metersPerSecond)*(mph?2.236936f:3.6f))+.5f);
}
struct State {
 int rpm,limit,gear,top;
 bool pedal;
 int speed=0;
 bool mph=false;
 bool shift()const{return !pedal&&gear>0&&gear<top&&rpm>=.94f*limit;}
 int scale()const{return std::max(3,(limit+999)/1000);}
 float angle()const{return beginAngle+sweep*std::min(1.f,rpm/(1000.f*scale()));}
};
inline PointF polar(float degrees,float r){
 float a=degrees*.01745329252f;
 return {X+cosf(a)*r,Y+sinf(a)*r};
}
inline void arc(Graphics& g,float r,float a,float len,float w,unsigned c){
 Pen p(Color(c),w);
 g.DrawArc(&p,X-r,Y-r,r*2,r*2,a,len);
}
inline void line(Graphics& g,float a,float from,float to,float w,unsigned c){
 Pen p(Color(c),w);g.DrawLine(&p,polar(a,from),polar(a,to));
}
inline void text(Graphics& g,const wchar_t* s,float x,float y,float height,unsigned c,float width=0,bool italic=true){
 FontFamily family(L"Arial");
 GraphicsPath path;
 path.AddString(s,-1,&family,FontStyleBold,100.f,PointF(0,0),nullptr);
 RectF b;path.GetBounds(&b);
 if(b.Height<=0||b.Width<=0)return;
 float k=height/b.Height;
 float sx=width>0?width/b.Width:k;
 float tilt=italic?-.19f*k:0;
 Matrix m(sx,0,tilt,k,x-sx*(b.X+b.Width*.5f)-tilt*(b.Y+b.Height*.5f),y-k*(b.Y+b.Height*.5f));
 path.Transform(&m);SolidBrush brush{Color(c)};g.FillPath(&brush,&path);
}
inline void disc(Graphics& g,float r,unsigned c){
 SolidBrush b{Color(c)};g.FillEllipse(&b,X-r,Y-r,r*2,r*2);
}
inline void face(Graphics& g,State s){
 g.Clear(Color(0u));g.SetSmoothingMode(SmoothingModeAntiAlias);
 disc(g,225,0xc0060b18);disc(g,197,0xaa081428);
 arc(g,224,0,360,3,0x9907131f);arc(g,218,140,260,2,0xce7ebdce);
 arc(g,229,beginAngle,sweep,8,0x2422fff0);arc(g,229,beginAngle,sweep,2,0xdd4ff5f5);
 arc(g,219,beginAngle,sweep,12,0x2234d4ff);
 arc(g,200,beginAngle,sweep,21,0xc0143349);
 arc(g,183,beginAngle,sweep,2,0xc465b0c9);
 arc(g,124,beginAngle,sweep,2,0x7087c6db);
 int scale=s.scale();
 float red=beginAngle+sweep*.90f*s.limit/(1000*scale);
 arc(g,200,red,beginAngle+sweep-red,21,0xae9a193a);
 arc(g,229,red,beginAngle+sweep-red,4,hot);
 for(int i=0;i<60;++i){
  float a=beginAngle+i*sweep/60;
  line(g,a,188,212,2.4f,0xee030d1d);
 }
 int step=(scale+9)/10;
 for(int i=0;i<=scale*5;++i){
  float a=beginAngle+sweep*i/(scale*5);
  bool major=i%5==0;
  if(!major&&scale>14)continue;
  line(g,a,major?161.f:174.f,184,major?4.f:2.f,a>=red?hot:major?white:0xb997d4e4);
  if(major&&(i/5)%step==0){
   auto p=polar(a,143);
   wchar_t num[8];swprintf_s(num,L"%d",i/5);
   text(g,num,p.X,p.Y,24,a>=red?0xffff7682:white,i>=50?32.f:17.f);
  }
 }
 arc(g,109,155,81,1.8f,0x775bbfc8);
 arc(g,109,304,81,1.8f,0x775bbfc8);
 arc(g,85,0,360,4,0xff081221);
 disc(g,83,0xef060c19);
 arc(g,82,0,360,2,0xff326378);
 arc(g,78,198,144,2,0xb843f5ed);
 arc(g,78,18,144,2,0xb843f5ed);
 text(g,L"RPM  x  1000",X,141,11,0xff93cadb,102);
 // Lower readout with slanted end caps and matching edge lights.
 PointF panel[]={{119,358},{391,358},{368,429},{96,429}};
 SolidBrush b{Color(0xf3050d1b)};g.FillPolygon(&b,panel,4);
 Pen rim(Color(0xff438395),2.f);g.DrawPolygon(&rim,panel,4);
 for(int i=0;i<3;i++){
  Pen stripe(Color(0xff24d9d2),5.f);
  g.DrawLine(&stripe,400.f+10*i,361.f,382.f+10*i,416.f);
 }
 text(g,s.mph?L"mph":L"km/h",312,401,20,ice,s.mph?52.f:64.f);
 arc(g,217,62,56,2,0xaa4ce0ec);
}
// One immutable atlas per vehicle setup. The game only receives draw commands
// on subsequent frames, never an update to a texture it is already using.
constexpr int A=1024;
inline ULONG_PTR token=0;
inline int atlasLimit=0,atlasTop=0;
inline bool atlasMph=false;
inline bool init(){
 if(token)return true;
 GdiplusStartupInput input;
 return GdiplusStartup(&token,&input,nullptr)==Ok;
}
inline void makeAtlas(uint32_t* pixels,State s){
 Bitmap out(A,A,A*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(pixels));
 Graphics g(&out);face(g,s);
 float red=beginAngle+sweep*.9f*s.limit/(1000*s.scale());
 for(int i=0;i<60;++i){
  float start=beginAngle+i*sweep/60;
  auto center=polar(start+sweep/120,200);
  g.TranslateTransform(32.f+64*(i%8)+512-center.X,32.f+64*(i/8)-center.Y);
  unsigned c=start>=red?hot:start>=red-17?0xffffbf49:ice;
  float n=sweep/60-.78f;
  arc(g,200,start,n,33,0x30000000|(c&0xffffff));
  arc(g,200,start,n,18,c);
  arc(g,206,start,n,4,0xcfffffff);
  g.ResetTransform();
 }
 for(int i=0;i<10;++i){
  wchar_t d[]={wchar_t(L'0'+i),0};
  text(g,d,24.f+i*48,550,46,white,i==1?18.f:29.f);
 }
 for(int i=0;i<18;++i){
  wchar_t gear[8];
  if(i>=2)swprintf_s(gear,L"%d",i-1);else wcscpy_s(gear,i?L"N":L"R");
  text(g,gear,64.f+128*(i%8),638.f+108*(i/8),86,white,i>=11?97.f:i==2?39.f:65.f);
 }
 wchar_t mode[16];swprintf_s(mode,L"M   /   %d",s.top);
 text(g,mode,80,930,14,ice,62);
 text(g,L"CLUTCH",240,930,14,0xffffcb50,90);
 SolidBrush alert{Color(hot)};g.FillRectangle(&alert,337,915,126,30);
 text(g,L"SHIFT",400,930,18,white,83);
 g.TranslateTransform(780-X,916-Y);arc(g,82,0,360,5,hot);
}
template<class Canvas> inline void render(Canvas& canvas,State s){
 canvas.part(0,0,W,H,X,H*.5f);
 float a=s.angle();
 for(int i=0;i<60;++i){
  float mid=beginAngle+(i+.5f)*sweep/60;
  if(mid>a)break;
  auto c=polar(mid,200);
  canvas.part(512+64*(i%8),64*(i/8),64,64,c.X,c.Y);
 }
 auto blade=[&](float width,unsigned color){
  PointF pts[]={polar(a-width,84),polar(a-.35f,220),polar(a+.35f,220),polar(a+width,84)};
  canvas.poly(pts,color);
 };
 blade(9,0x66ff3b00);blade(5,0xffff5926);blade(2,0xfffff6c2);
 int idx=std::clamp(s.gear,-1,16)+1;
 canvas.part(128*(idx%8),584+108*(idx/8),128,108,X,233);
 canvas.part(s.pedal?160:0,910,160,40,X,299);
 if(s.shift()){
  canvas.part(320,910,160,40,X,141);
  canvas.part(692,828,176,176,X,Y);
 }
 char digits[12];int digitCount=sprintf_s(digits,"%d",s.speed);
 for(int i=0;i<digitCount;++i)
  canvas.part((digits[i]-'0')*48,520,48,60,209+(i-(digitCount-1)*.5f)*35.f,393);
}
// The whole dial on the CPU, for launchers that only draw whole pictures.
// Same parts at the same places as with drawImagePart. The face with its lit
// segments stays between two pictures, only changed segments are drawn or taken back.
struct Painter {
 static constexpr int Led=64,Side=Led+1;
 const uint32_t* atlas=nullptr;
 std::vector<uint32_t> layer,under; // under: what each lit segment covered
 int lit=0,seen=0;
 uint32_t* out=nullptr;
 Graphics* g=nullptr;
 static uint32_t over(uint32_t back,uint32_t front){
  const uint32_t rest=256-(front>>24)-(front>>31);
  return front+((((back&0xff00ff)*rest>>8)&0xff00ff)|(((back>>8&0xff00ff)*rest)&0xff00ff00));
 }
 void blend(uint32_t* to,int u,int v,int w,int h,float cx,float cy)const{
  const float fx=cx-w*.5f,fy=cy-h*.5f;
  const int x0=int(std::floor(fx)),y0=int(std::floor(fy));
  const uint32_t ax=uint32_t((fx-x0)*16),ay=uint32_t((fy-y0)*16);
  const uint32_t k[]={(16-ax)*(16-ay),ax*(16-ay),(16-ax)*ay,ax*ay};
  auto at=[&](int x,int y){return x<0||y<0||x>=w||y>=h?0u:atlas[size_t(v+y)*A+u+x];};
  for(int y=0;y<=h;++y){
   if(y0+y<0||y0+y>=H)continue;
   for(int x=0;x<=w;++x){
    if(x0+x<0||x0+x>=W)continue;
    const uint32_t p[]={at(x,y),at(x-1,y),at(x,y-1),at(x-1,y-1)};
    if(!(p[0]|p[1]|p[2]|p[3]))continue;
    uint32_t rb=0,ag=0;
    for(int i=0;i<4;++i){rb+=(p[i]&0xff00ff)*k[i];ag+=(p[i]>>8&0xff00ff)*k[i];}
    auto& pixel=to[size_t(y0+y)*W+x0+x];
    pixel=over(pixel,(rb>>8&0xff00ff)|(ag&0xff00ff00));
   }
  }
 }
 // Copies the square of one segment out of the layer or back into it.
 void square(int i,bool back){
  const auto c=polar(beginAngle+(i+.5f)*sweep/60,200);
  const int x0=int(std::floor(c.X-Led*.5f)),y0=int(std::floor(c.Y-Led*.5f));
  const int from=std::max(0,x0),to=std::min(W,x0+Side);
  for(int y=std::max(0,y0);y<std::min(H,y0+Side);++y){
   auto a=&layer[size_t(y)*W+from],b=&under[(size_t(i)*Side+y-y0)*Side+from-x0];
   if(back)std::copy(b,b+(to-from),a);else std::copy(a,a+(to-from),b);
  }
 }
 // The segments are complete: everything after them changes with every picture.
 void finish(){
  if(seen<0)return;
  while(lit>seen)square(--lit,true);
  seen=-1;
  std::copy(layer.begin(),layer.end(),out);
 }
 void part(int u,int v,int w,int h,float cx,float cy){
  if(w==W)return; // the face is in the layer already
  if(w==Led){
   if(seen==lit){square(lit,false);blend(layer.data(),u,v,w,h,cx,cy);++lit;}
   ++seen;return;
  }
  finish();
  g->Flush(FlushIntentionSync);
  blend(out,u,v,w,h,cx,cy);
 }
 void poly(const PointF* pts,unsigned argb){finish();SolidBrush b{Color(argb)};g->FillPolygon(&b,pts,4);}
 void paint(const uint32_t* atlasPixels,uint32_t* pixels,const State& s){
  if(layer.empty()){
   atlas=atlasPixels;
   layer.assign(size_t(W)*H,0u);under.resize(size_t(60)*Side*Side);lit=0;
   blend(layer.data(),0,0,W,H,X,H*.5f);
  }
  out=pixels;seen=0;
  Bitmap target(W,H,W*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(pixels));
  Graphics graphics(&target);graphics.SetSmoothingMode(SmoothingModeAntiAlias);
  g=&graphics;
  render(*this,s);
  graphics.Flush(FlushIntentionSync);
  g=nullptr;
 }
};
inline void paint(const uint32_t* atlas,uint32_t* pixels,const State& s){Painter{}.paint(atlas,pixels,s);}
// Position on screen in fractions. The lower right corner stays in place.
struct Place {float x,y,dx,dy;};
inline Place place(float aspect,int percent){
 float dx=std::min(.238f,.326f/aspect)/W*std::clamp(percent,50,150)*.01f,dy=dx*aspect;
 return {.98f-dx*W,.951f-dy*H,dx,dy};
}
#ifndef TACH_PREVIEW
inline compat::Sheet sheet;
inline bool sheetReady=false;
// Only used where wingvin() is true.
struct Picture {
 std::vector<uint32_t> atlas,pixels;
 int id=-1;
 State shown{};
 Painter painter;
 void clear(){if(id>=0)releaseTexture(id);*this=Picture{};}
 bool update(const State& s){
  if(id>=0&&s.rpm==shown.rpm&&s.gear==shown.gear&&s.pedal==shown.pedal&&s.speed==shown.speed)return true;
  pixels.resize(size_t(W)*H);
  painter.paint(atlas.data(),pixels.data(),s);
  shown=s;
  return compat::repaint(id,pixels.data(),W,H);
 }
};
inline Picture picture;
struct Overlay {
 float x,y,dx,dy;
 void part(int u,int v,int w,int h,float cx,float cy){
  compat::part(sheet,u,v,w,h,x+(cx-w*.5f)*dx,y+(cy-h*.5f)*dy,w*dx,h*dy);
 }
 void poly(const PointF* pts,unsigned argb){
  float xy[8];
  for(int i=0;i<4;i++){xy[2*i]=x+pts[i].X*dx;xy[2*i+1]=y+pts[i].Y*dy;}
  drawPoly(xy,4,(argb<<8)|(argb>>24));
 }
};
inline void stop(){
 compat::clear(sheet);picture.clear();
 sheetReady=false;atlasLimit=atlasTop=0;
 if(token)GdiplusShutdown(token);
 token=0;
}
inline void show(float rpm,float limit,int gear,int top,bool pedal,float vehicleSpeed,int percent,bool mph){
 if(!std::isfinite(rpm)||!std::isfinite(limit)||limit<1000)return;
 State s{int(std::clamp(rpm,0.f,40000.f)+.5f),int(limit+.5f),gear,top,pedal,reading(vehicleSpeed,mph),mph};
 if(atlasLimit!=s.limit||atlasTop!=top||atlasMph!=mph){
  compat::clear(sheet);picture.clear();
  sheetReady=false;atlasLimit=s.limit;atlasTop=top;atlasMph=mph;
  if(init()){
   std::vector<uint32_t> pixels(A*A);
   makeAtlas(pixels.data(),s);
   if(compat::wingvin()){
    picture.atlas=std::move(pixels);
    sheetReady=picture.update(s);
    if(sheetReady)logLine("[RealDriversMod] HUD drawn as one picture");
   }else sheetReady=compat::make(sheet,std::move(pixels),A,A);
  }
  logLine(sheetReady?"[RealDriversMod] HUD atlas ready":"[RealDriversMod] HUD text fallback");
 }
 if(sheetReady){
  RECT r{};float aspect=16.f/9;
  if(GetClientRect(GetForegroundWindow(),&r)&&r.bottom>0&&r.right>0)aspect=float(r.right)/r.bottom;
  auto spot=place(aspect,percent);
  if(compat::wingvin()){
   if(picture.update(s))drawImage(picture.id,spot.x,spot.y,W*spot.dx,H*spot.dy,1.f);
   return;
  }
  Overlay hud{spot.x,spot.y,spot.dx,spot.dy};
  render(hud,s);
 }else{
  char line[64],g[8];
  if(gear>0)sprintf_s(g,"%d",gear);else strcpy_s(g,gear?"R":"N");
  sprintf_s(line,"M  %s / %d    %d %s   %s",g,top,s.speed,mph?"mph":"km/h",pedal?"CLUTCH":s.shift()?"SHIFT":"");
  drawText(line,.865f,.83f,.023f*std::clamp(percent,50,150)*.01f,0xffffffff,1);
 }
}
#endif
}
