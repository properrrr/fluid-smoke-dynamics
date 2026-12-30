#include <windows.h>
#include <windowsx.h>
#include <xinput.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include "actions.hpp"
#include <vise.hpp>
#include <atomic>
#include <thread>
#include <objidl.h>
#include <gdiplus.h>
#include "panel.hpp"
using namespace panel;
namespace fs=std::filesystem;
namespace {
HMODULE self;
std::atomic_bool stopping=false;
std::thread& worker=*new std::thread;
UI ui;
HWND wnd,game;
fs::path ini;
fs::file_time_type stamp;
bool existed=false,drag=false,shown=false,armed=false;
ULONGLONG lastEdit=0,confirmEnd=0;
int hotkey='S',mods=3;
constexpr wchar_t klass[]=L"SmokeSettings414Window";
vise::Host host;
vise_handle_t tickID{};
std::atomic<ULONGLONG> protectUntil{0},lookUntil{0};
constexpr uint32_t action(std::string_view name){
 uint32_t h=0;for(unsigned char c:name){if(c>='A'&&c<='Z')c+=32;h+=c;h+=h<<10;h^=h>>6;}
 h+=h<<3;h^=h>>11;return h+(h<<15);
}
static_assert(action("INPUT_VEH_EXIT")==inputs::exitAction);
void VISE_CALL tick(void*,double){
 auto until=protectUntil.load();if(!until)return;
 auto now=GetTickCount64();if(now>=until)return;
 auto block=[](unsigned key){vise::NativeCall n;n.push_u64(0);n.push_u64(key);n.push_u64(1);host.invoke_native(inputs::disableAction,n);};
 if(now<lookUntil.load()){block(action("INPUT_LOOK_LR"));block(action("INPUT_LOOK_UD"));}
 for(auto id:{action("INPUT_ATTACK"),action("INPUT_ATTACK2"),action("INPUT_VEH_ATTACK"),action("INPUT_VEH_ATTACK2"),
     action("INPUT_VEH_PASSENGER_ATTACK"),action("INPUT_MELEE_ATTACK"),action("INPUT_VEH_SELECT_NEXT_WEAPON"),
     action("INPUT_VEH_SELECT_PREV_WEAPON"),action("INPUT_SELECT_NEXT_WEAPON"),action("INPUT_SELECT_PREV_WEAPON")})block(id);
}
struct MouseInput{
 IDirectInput8W* api=nullptr;
 IDirectInputDevice8W* device=nullptr;
 bool relative=false,left=false,first=true;
 float x=404,y=63;
 int scroll=0,still=0;bool centered=false;
 POINT prev{};
 void release(){
  if(device){device->Unacquire();device->Release();device=nullptr;}
  if(api){api->Release();api=nullptr;}
  lookUntil=protectUntil=0;
 }
 void start(){
  release();*this=MouseInput{};GetCursorPos(&prev);left=GetAsyncKeyState(VK_LBUTTON)<0;
  if(FAILED(DirectInput8Create(self,DIRECTINPUT_VERSION,IID_IDirectInput8W,(void**)&api,nullptr)))return;
  if(FAILED(api->CreateDevice(GUID_SysMouse,&device,nullptr)))return;
  if(FAILED(device->SetDataFormat(&c_dfDIMouse2))||FAILED(device->SetCooperativeLevel(game,DISCL_NONEXCLUSIVE|DISCL_FOREGROUND))){release();return;}
  device->Acquire();
 }
} mouse;
HBITMAP cached=nullptr;bool refresh=true;
int cachedW=0,cachedH=0;

int scalePct=100;
COLORREF rgb(unsigned c){return RGB(c>>16,(c>>8)&255,c&255);}
struct Canvas{
 HDC dc;float scale;bool smooth;
 int px(int v)const{return int(std::lround(v*scale));}
 void box(int x,int y,int w,int h,int r,unsigned color){
  RECT rect{px(x),px(y),px(x+w),px(y+h)};
  if(r<=0||!smooth){auto b=CreateSolidBrush(rgb(color));FillRect(dc,&rect,b);DeleteObject(b);return;}
  using namespace Gdiplus;
  Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
  SolidBrush brush(Color(0xff000000u|color));
  float l=x*scale,t=y*scale,a=w*scale,b=h*scale,d=std::min({2*r*scale,a,b});
  GraphicsPath path;
  path.AddArc(l,t,d,d,180.f,90.f);path.AddArc(l+a-d,t,d,d,270.f,90.f);
  path.AddArc(l+a-d,t+b-d,d,d,0.f,90.f);path.AddArc(l,t+b-d,d,d,90.f,90.f);
  path.CloseFigure();g.FillPath(&brush,&path);
 }
 void text(int x,int y,int w,int h,const char*s,int size,unsigned col,int bold=0,int align=0,bool multi=false){
  RECT r{px(x),px(y),px(x+w),px(y+h)};wchar_t buf[1024]={};
  MultiByteToWideChar(CP_UTF8,0,s,-1,buf,1024);
  auto f=CreateFontW(-px(size),0,0,0,bold?600:400,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  auto old=SelectObject(dc,f);SetTextColor(dc,rgb(col));SetBkMode(dc,TRANSPARENT);
  DrawTextW(dc,buf,-1,&r,DT_NOPREFIX|DT_END_ELLIPSIS|(multi?DT_WORDBREAK:DT_SINGLELINE|DT_VCENTER)|(align==1?DT_CENTER:align==2?DT_RIGHT:DT_LEFT));
  SelectObject(dc,old);DeleteObject(f);
 }
 void wrap(int x,int y,int w,int h,const char*s,int size,unsigned c){text(x,y,w,h,s,size,c,0,0,true);}
};
bool smoothing=false;
void repaint(){refresh=true;if(wnd)InvalidateRect(wnd,nullptr,FALSE);}
void changed(){ui.dirty=true;lastEdit=GetTickCount64();repaint();}
bool load(){
 std::error_code e;existed=fs::exists(ini,e);if(e)return false;
 std::string raw;
 if(existed){stamp=fs::last_write_time(ini,e);if(e)return false;
  std::ifstream in(ini);if(!in)return false;raw.assign(std::istreambuf_iterator<char>(in),{});if(in.bad())return false;}
 ui.start=ui.v=Looks::read(raw);ui.error=ui.confirm=false;return true;
}
bool save(){
 std::error_code e;
 if(fs::exists(ini,e)!=existed||e)return false;
 if(existed){
  if(fs::last_write_time(ini,e)!=stamp||e)return false;
  auto backup=ini;backup.replace_extension(L".before_test_menu.ini");
  if(!fs::exists(backup,e)&&!fs::copy_file(ini,backup,e))return false;
 }
 auto tmp=ini;tmp+=L".menu.tmp";
 std::ofstream out(tmp,std::ios::trunc);if(!out)return false;
 write_settings(out,ui.v);out.close();if(!out)return false;
 if(!MoveFileExW(tmp.c_str(),ini.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return false;
 existed=true;stamp=fs::last_write_time(ini,e);return !e;
}
void flush(){
 if(!ui.dirty)return;
 ui.error=!save();ui.dirty=ui.error;lastEdit=GetTickCount64();repaint();
}
void closePanel(){
 if(!shown)return;
 drag=false;shown=false;mouse.release();
 ShowWindow(wnd,SW_HIDE);flush();
}
bool place(){
 RECT r{};POINT pt{};
 if(!IsWindow(game)||IsIconic(game)||!GetClientRect(game,&r)||!ClientToScreen(game,&pt)||r.right<400||r.bottom<320)return false;
 int pad=std::clamp(int(r.bottom/60),10,36);
 float scale=std::min({std::clamp(r.bottom/1240.f,1.f,1.6f)*scalePct/100.f,(r.right-2.f*pad)/W,(r.bottom-2.f*pad)/H});
 int w=int(std::lround(W*scale)),h=int(std::lround(H*scale)),x=pt.x+r.right-w-pad,y=pt.y+pad;
 RECT prev{};GetWindowRect(wnd,&prev);
 if(prev.left!=x||prev.top!=y||prev.right-prev.left!=w||prev.bottom-prev.top!=h){
  SetWindowPos(wnd,HWND_TOPMOST,x,y,w,h,SWP_NOACTIVATE);
  auto shape=CreateRoundRectRgn(0,0,w+1,h+1,int(36*scale),int(36*scale));if(!SetWindowRgn(wnd,shape,FALSE))DeleteObject(shape);
  repaint();
 }
 return true;
}
void openPanel(){
 HWND target=GetForegroundWindow();DWORD pid=0;GetWindowThreadProcessId(target,&pid);
 if(!target||pid!=GetCurrentProcessId()||target==wnd||IsIconic(target))return;
 if(ui.dirty){flush();if(ui.dirty)ui.dirty=false;}
 if(!load()){MessageBeep(MB_ICONERROR);return;}
 game=target;if(!place())return;
 ui.section(0);shown=true;mouse.start();
 ShowWindow(wnd,SW_SHOWNOACTIVATE);repaint();
}
void command(int key,bool fast=false){
 if(key!='U'&&key!='R')ui.confirm=0;
 switch(key){
 case VK_ESCAPE:case VK_BACK:closePanel();return;
 case VK_PRIOR:ui.section(ui.tab-1);break;
 case VK_NEXT:case VK_TAB:ui.section(ui.tab+1);break;
 case VK_UP:ui.select(ui.row-1);break;
 case VK_DOWN:ui.select(ui.row+1);break;
 case VK_RETURN:case VK_SPACE:case VK_LEFT:case VK_RIGHT:
  for(int n=fast&&ui.slider(ui.id())?5:1;n>0;n--)if(ui.change(key==VK_LEFT?-1:1))changed();
  break;
 case 'R':case 'U':
  if(ui.confirm==key&&GetTickCount64()<=confirmEnd){
   if(key=='R')ui.v.restore((1u<<PAGES)-1u);else ui.v=ui.start;
   ui.confirm=0;changed();
  }else{ui.confirm=key;confirmEnd=GetTickCount64()+3000;}break;
 }
 repaint();
}
void pointer(int x,int y,bool moving){
 ui.controller=false;if(moving)ui.confirm=0;
 if(!moving){
  if(x>=699&&y<57){closePanel();return;}
  if(x>=17&&x<175&&y>=488&&y<520){command('R');return;}
  if(x>=17&&x<175&&y>=525&&y<555){command('U');return;}
  ui.confirm=false;
  if(x<185&&y>=Y&&y<Y+37*tabs){ui.section((y-Y)/37);repaint();return;}
  if(x<L||y<Y||y>=Y+dy*visible)return;
  int p=ui.top+(y-Y)/dy;if(p>=ui.size())return;
  ui.select(p);repaint();
  if(ui.slider(ui.id())){if(x<rail-10||x>rail+span+12)return;drag=true;}
  else{command(x>=520&&x<615?VK_LEFT:VK_RIGHT);return;}
 }
 if(drag&&ui.change(1,std::clamp(float(x-rail)/span,0.f,1.f)))changed();
}
void readMouse(ULONGLONG now){
 if(!shown||GetForegroundWindow()!=game)return;
 RECT panel{},clip{};POINT pt{};CURSORINFO ci{sizeof(CURSORINFO)};
 if(!GetWindowRect(wnd,&panel)||!GetCursorPos(&pt))return;
 int w=panel.right-panel.left,h=panel.bottom-panel.top;if(w<1||h<1)return;
 bool hidden=GetCursorInfo(&ci)&&!(ci.flags&CURSOR_SHOWING);
 bool pinned=GetClipCursor(&clip)&&(clip.right-clip.left<4||clip.bottom-clip.top<4);
 DIMOUSESTATE2 state{};
 bool raw=mouse.device&&SUCCEEDED(mouse.device->GetDeviceState(sizeof(state),&state));
 if(!raw&&mouse.device)mouse.device->Acquire();
 // Some launchers re-center a visible cursor each frame.
 if(raw&&!drag&&!hidden&&!pinned){
  bool stationary=std::abs(pt.x-mouse.prev.x)<=1&&std::abs(pt.y-mouse.prev.y)<=1;
  if(!stationary){mouse.still=0;mouse.centered=false;}
  else if((std::abs(state.lX)+std::abs(state.lY)>2)&&!PtInRect(&panel,pt)){
   if(++mouse.still>=5)mouse.centered=true;
  }
 }
 bool relative=drag?mouse.relative:(hidden||pinned||mouse.centered);
 bool left=GetAsyncKeyState(VK_LBUTTON)<0;
 bool pressed=left&&!mouse.left;
 mouse.left=left;
 int dx=raw?state.lX:pt.x-mouse.prev.x,dy_=raw?state.lY:pt.y-mouse.prev.y;
 mouse.prev=pt;
 if(mouse.first){mouse.first=false;dx=dy_=0;pressed=false;}
 if(relative){
  if(!mouse.relative){mouse.x=404;mouse.y=63;}
  mouse.x=std::clamp(mouse.x+dx*0.82f*W/w,2.f,float(W-3));
  mouse.y=std::clamp(mouse.y+dy_*0.82f*H/h,2.f,float(H-3));
 }
 if(relative!=mouse.relative||(relative&&(dx||dy_)))InvalidateRect(wnd,nullptr,FALSE);
 mouse.relative=relative;
 bool inside=relative||PtInRect(&panel,pt);
 int x=relative?int(mouse.x):int((pt.x-panel.left)*W/w);
 int y=relative?int(mouse.y):int((pt.y-panel.top)*H/h);
 if(inside||drag){
  protectUntil=now+120;
  if(dx||dy_||left)lookUntil=now+110;
  if(pressed)pointer(x,y,false);
  else if(drag&&left)pointer(x,y,true);
  if(shown&&raw&&!drag&&state.lZ){
   mouse.scroll+=std::clamp<LONG>(state.lZ,-1200,1200);
   while(std::abs(mouse.scroll)>=WHEEL_DELTA){int d=mouse.scroll>0?1:-1;command(d>0?VK_UP:VK_DOWN);mouse.scroll-=d*WHEEL_DELTA;}
  }
 }
 if(!left)drag=false;
}
LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
 try{
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{
  PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
  RECT r{};GetClientRect(w,&r);
  auto mem=CreateCompatibleDC(dc);
  if(!cached||cachedW!=r.right||cachedH!=r.bottom){
   if(cached)DeleteObject(cached);
   cached=CreateCompatibleBitmap(dc,r.right,r.bottom);cachedW=r.right;cachedH=r.bottom;refresh=true;
  }
  auto old=SelectObject(mem,cached);
  if(refresh){
   Canvas c{mem,r.right/float(W),smoothing};
   auto brush=CreateSolidBrush(rgb(bg));FillRect(mem,&r,brush);DeleteObject(brush);
   ui.draw(c);refresh=false;
  }
  BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);
  if(mouse.relative){
   int side=std::max(22,32*int(r.right)/W);
   DrawIconEx(dc,int(mouse.x*r.right/W),int(mouse.y*r.bottom/H),LoadCursor(nullptr,IDC_ARROW),side,side,0,nullptr,DI_NORMAL);
  }
  SelectObject(mem,old);DeleteDC(mem);EndPaint(w,&ps);return 0;}
 case WM_CLOSE:closePanel();return 0;
 case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
 case WM_MOUSEWHEEL:if(shown&&!drag&&!mouse.device)command(GET_WHEEL_DELTA_WPARAM(a)>0?VK_UP:VK_DOWN);return 0;
 }
 }catch(...){shown=false;mouse.release();ShowWindow(w,SW_HIDE);}
 return DefWindowProcW(w,msg,a,b);
}
bool down(int k){return (GetAsyncKeyState(k)&0x8000)!=0;}
bool chord(){return down(hotkey)&&(!(mods&1)||down(VK_CONTROL))&&(!(mods&2)||down(VK_SHIFT))&&(!(mods&4)||down(VK_MENU));}
void run(){
 using SetDpi=DPI_AWARENESS_CONTEXT (WINAPI *)(DPI_AWARENESS_CONTEXT);
 if(auto setDpi=reinterpret_cast<SetDpi>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetThreadDpiAwarenessContext")))setDpi(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 ULONG_PTR token=0;Gdiplus::GdiplusStartupInput startup;
 smoothing=Gdiplus::GdiplusStartup(&token,&startup,nullptr)==Gdiplus::Ok;
 struct Cleanup{ULONG_PTR token;~Cleanup(){if(token)Gdiplus::GdiplusShutdown(token);}} cleanup{smoothing?token:0};

 try{
 wchar_t file[2048]{};GetModuleFileNameW(self,file,2048);auto dir=fs::path(file).parent_path();
 ini=settings_file(dir);
 auto config=dir/L"SmokeMenu.ini";
 int k=GetPrivateProfileIntW(L"Menu",L"Key",83,config.c_str());
 if((k>=65&&k<=90)||(k>=112&&k<=123)){
  hotkey=k;mods=GetPrivateProfileIntW(L"Menu",L"Modifiers",3,config.c_str())&7;
  ui.shortcut=std::string(mods&1?"Ctrl + ":"")+(mods&2?"Shift + ":"")+(mods&4?"Alt + ":"")+(k>=112?"F"+std::to_string(k-111):std::string(1,char(k)));
 }
 scalePct=std::clamp(int(GetPrivateProfileIntW(L"Menu",L"ScalePercent",100,config.c_str())),70,150);
 bool padEnabled=GetPrivateProfileIntW(L"Menu",L"Controller",1,config.c_str())!=0;
 WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=self;wc.lpszClassName=klass;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 if(!RegisterClassW(&wc))return;
 wnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,klass,L"Smoke settings",WS_POPUP,0,0,W,H,nullptr,nullptr,self,nullptr);
 if(!wnd){UnregisterClassW(klass,self);return;}
 constexpr int keys[]={VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_PRIOR,VK_NEXT,VK_RETURN,'U','R'};
 bool was[std::size(keys)]{};ULONGLONG due[std::size(keys)]{},positionAt=0;

 bool held=chord();WORD prev=0;int pad=-1;ULONGLONG nextSearch=0,repeat=0;
 constexpr WORD combo=XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER|XINPUT_GAMEPAD_DPAD_UP;
 while(!stopping){
  MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  ULONGLONG now=GetTickCount64();
  HWND fg=GetForegroundWindow();
  if(shown&&fg!=game)closePanel();
  if(shown&&now>=positionAt){positionAt=now+200;if(!place())closePanel();}
  if(shown)readMouse(now);
  if(shown){
   for(size_t j=0;j<std::size(keys);j++){
    int k=keys[j];bool hit=down(k);
    if((k=='U'||k=='R')&&!down(VK_CONTROL))hit=false;
    bool rep=k==VK_UP||k==VK_DOWN||((k==VK_LEFT||k==VK_RIGHT)&&ui.slider(ui.id()));
    if(hit&&!drag&&(!was[j]||(rep&&now>=due[j]))){ui.controller=false;command(k,down(VK_SHIFT));due[j]=now+(was[j]?85:370);}
    was[j]=hit;
   }
  }
  if(ui.dirty&&now-lastEdit>(ui.error?1500:240))flush();
  if(ui.confirm&&now>confirmEnd){ui.confirm=false;repaint();}
  DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
  bool key=chord();WORD buttons=0;
  if(padEnabled&&pid==GetCurrentProcessId()){
   XINPUT_STATE state{};
   if(pad<0&&now>=nextSearch){nextSearch=now+1200;for(int n=0;n<4;n++)if(XInputGetState(n,&state)==ERROR_SUCCESS){pad=n;break;}}
   if(pad>=0){if(XInputGetState(pad,&state)==ERROR_SUCCESS)buttons=state.Gamepad.wButtons;else pad=-1;}
  }
  bool padHit=(buttons&combo)==combo&&(prev&combo)!=combo;
  if(pid==GetCurrentProcessId()&&((key&&!held)||padHit)){
   ui.controller=padHit;if(shown)closePanel();else openPanel();
  }else if(shown&&!drag&&(buttons&XINPUT_GAMEPAD_BACK)&&(buttons&combo)!=combo){
   WORD pressed=buttons&~prev;
   if(pressed)repeat=now+375;
   else if(now>=repeat){pressed=buttons&(ui.slider(ui.id())?15:3);repeat=now+95;}
   if(pressed){
    ui.controller=true;
    if(pressed&XINPUT_GAMEPAD_B)command(VK_ESCAPE);
    else if(pressed&XINPUT_GAMEPAD_X)command('R');
    else if(pressed&XINPUT_GAMEPAD_Y)command('U');
    else if(pressed&XINPUT_GAMEPAD_A)command(VK_RETURN);
    else if(pressed&1)command(VK_UP);
    else if(pressed&2)command(VK_DOWN);
    else if(pressed&4)command(VK_LEFT);
    else if(pressed&8)command(VK_RIGHT);
    else if(pressed&XINPUT_GAMEPAD_LEFT_SHOULDER)command(VK_PRIOR);
    else if(pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER)command(VK_NEXT);
   }
  }
  prev=buttons;held=key;
  MsgWaitForMultipleObjects(0,nullptr,FALSE,shown?8:40,QS_ALLINPUT);
 }
 closePanel();flush();
 }catch(...){}
 mouse.release();if(cached){DeleteObject(cached);cached=nullptr;}
 if(wnd){DestroyWindow(wnd);wnd=nullptr;}UnregisterClassW(klass,self);
}
}
BOOL WINAPI DllMain(HINSTANCE m,DWORD why,LPVOID){
 if(why==DLL_PROCESS_ATTACH){self=m;DisableThreadLibraryCalls(m);}
 return TRUE;
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1*h,vise_plugin_info_v1* info){
 if(!h||!info)return VISE_ERR_INVALID_ARG;
 if(h->abi_major!=1)return VISE_ERR_ABI_MISMATCH;
 if(worker.joinable())return VISE_ERR_ALREADY_REGISTERED;
 auto status=vise::fill_info(info,"fluid-smoke-dynamics-menu","4.1.14","Settings test");
 if(status!=VISE_OK)return status;
 info->abi_minor=1;stopping=false;
 host=vise::Host(h);status=host.register_tick(tick,nullptr,&tickID);if(status!=VISE_OK)return status;
 try{worker=std::thread(run);}catch(...){host.unregister_tick(tickID);return VISE_ERR_INTERNAL;}
 return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*){
 stopping=true;
 if(worker.joinable())worker.join();
 host.unregister_tick(tickID);host=vise::Host{};

}
