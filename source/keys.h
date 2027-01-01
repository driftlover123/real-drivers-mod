// Real key states. Kerosene and own_filter.h hide the keys of this mod from the game by
// redirecting GetAsyncKeyState in other modules. In WingVIn Kerosene also redirects it in
// this mod, which then hid X, Q and E from itself. An address asked for directly is not
// redirected, in any launcher.
#pragma once
#include <windows.h>
namespace keys {
using State=SHORT(WINAPI*)(int);
inline State real(){
 static const State f=[]{
  auto m=GetModuleHandleW(L"user32.dll");
  auto p=m?reinterpret_cast<State>(GetProcAddress(m,"GetAsyncKeyState")):nullptr;
  return p?p:&GetAsyncKeyState;
 }();
 return f;
}
inline SHORT state(int k){return real()(k);}
// Presses by polling, short taps between two frames included. WingVIn also leaves hidden
// keys out of the key messages that the menu gets elsewhere.
struct Poll {
 bool was[256]{},started=false;
 template<class Read,class Hit> void update(bool focus,Read read,Hit hit){
  for(int k=8;k<256;++k){
   const SHORT s=read(k);
   if(started&&focus&&(s&0x8001)&&!was[k])hit(k);
   was[k]=(s&0x8000)!=0;
  }
  started=true;
 }
};
}
