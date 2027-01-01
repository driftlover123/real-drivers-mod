#pragma once
#include <windows.h>
#include <atomic>
// Mouse movement for the drift camera. Vodka pins the cursor and reads raw input.
// Registering raw input here would take the mouse away from it, because Windows
// keeps one registration per process. Instead read the same messages on the
// thread that already receives them, without changing or removing any.
namespace mouse {
inline std::atomic<long> x{0},y{0},total{0}; // total: way to both sides, only for the log
inline std::atomic<int> inside{0};
inline std::atomic<bool> seen{false};
inline HHOOK hook=nullptr;
inline ULONGLONG retry=0;
inline void add(const RAWINPUT& in){
 if(in.header.dwType!=RIM_TYPEMOUSE||(in.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE))return;
 if(!in.data.mouse.lLastX&&!in.data.mouse.lLastY)return;
 total+=labs(in.data.mouse.lLastX);x+=in.data.mouse.lLastX;y+=in.data.mouse.lLastY;seen=true;
}
inline LRESULT CALLBACK watch(int code,WPARAM removed,LPARAM data){
 ++inside;
 auto msg=reinterpret_cast<const MSG*>(data);
 if(code==HC_ACTION&&removed==PM_REMOVE&&msg&&msg->message==WM_INPUT){
  RAWINPUT in;UINT size=sizeof in;
  if(GetRawInputData(reinterpret_cast<HRAWINPUT>(msg->lParam),RID_INPUT,&in,&size,sizeof(RAWINPUTHEADER))!=UINT(-1))add(in);
 }
 LRESULT result=CallNextHookEx(nullptr,code,removed,data);
 --inside;
 return result;
}
// The window that raw mouse input goes to, or the focused game window.
inline HWND receiver(){
 RAWINPUTDEVICE list[16];UINT n=16;
 UINT got=GetRegisteredRawInputDevices(list,&n,sizeof(RAWINPUTDEVICE));
 if(got!=UINT(-1))for(UINT i=0;i<got;++i)
  if(list[i].usUsagePage==1&&list[i].usUsage==2&&list[i].hwndTarget)return list[i].hwndTarget;
 return GetForegroundWindow();
}
// Returns true when a new hook was placed.
inline bool start(ULONGLONG now){
 if(hook||now<retry)return false;
 retry=now+3000;
 HWND window=receiver();DWORD pid=0;
 DWORD thread=window?GetWindowThreadProcessId(window,&pid):0;
 if(!thread||pid!=GetCurrentProcessId())return false;
 hook=SetWindowsHookExW(WH_GETMESSAGE,watch,nullptr,thread);
 return hook!=nullptr;
}
inline void stop(){
 if(!hook)return;
 UnhookWindowsHookEx(hook);hook=nullptr;
 // The code goes away with the plugin, so let a running call finish.
 for(int i=0;i<50&&inside.load();++i)Sleep(1);
}
inline void discard(){x=0;y=0;}
}
