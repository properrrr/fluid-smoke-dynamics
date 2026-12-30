#include "panel.hpp"
#include <cassert>
using namespace panel;
UI ui;
enum {VK_ESCAPE=27,VK_BACK=8,VK_PRIOR=33,VK_NEXT=34,VK_TAB=9,VK_UP=38,VK_DOWN=40,VK_SPACE=32,VK_RETURN=13,VK_LEFT=37,VK_RIGHT=39};
enum {XINPUT_GAMEPAD_X=16384,XINPUT_GAMEPAD_A=4096,XINPUT_GAMEPAD_B=8192,XINPUT_GAMEPAD_Y=32768,XINPUT_GAMEPAD_LEFT_SHOULDER=256,XINPUT_GAMEPAD_RIGHT_SHOULDER=512};
int confirmEnd;bool closed;
int clockNow=1000;int GetTickCount64(){return clockNow;}
void closePanel(){closed=true;}
void changed(){ui.dirty=true;}
void repaint(){}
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


using ULONGLONG=unsigned long long;using LONG=long;
struct RECT{int left,top,right,bottom;};
struct POINT{int x,y;};
struct CURSORINFO{int size,flags;};
struct DIMOUSESTATE2{LONG lX,lY,lZ;};
DIMOUSESTATE2 delta{};
bool shown=true,drag=false,hide=false,left=false,pin=false;
int game=1,wnd=2,fg=1;
int GetForegroundWindow(){return fg;}
bool GetWindowRect(int,RECT*r){*r={100,100,100+2*W,100+2*H};return true;}
POINT position{};
bool GetCursorPos(POINT*p){*p=position;return true;}
bool GetCursorInfo(CURSORINFO*c){c->flags=!hide;return true;}
bool GetClipCursor(RECT*r){*r={0,0,pin?1:3840,pin?1:1600};return true;}
bool PtInRect(RECT*r,POINT p){return p.x>=r->left&&p.x<r->right&&p.y>=r->top&&p.y<r->bottom;}
int GetAsyncKeyState(int){return left?-1:0;}
void InvalidateRect(int,void*,int){}
int protectUntil=0,lookUntil=0;
constexpr int VK_LBUTTON=1,FALSE=0,WHEEL_DELTA=120,CURSOR_SHOWING=1;
bool SUCCEEDED(int x){return x>=0;}
struct Fake {int GetDeviceState(int,DIMOUSESTATE2*p){*p=delta;return 0;}void Acquire(){}}dev;
struct M{Fake*device=&dev;
 bool relative=false,left=false,first=true;
 float x=404,y=63;
 int scroll=0,still=0;bool centered=false;
 POINT prev{};
}mouse;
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

void pad(int pressed){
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
int main(){
 ui.start=ui.v;auto old=ui.v.now;
 pad(4096);assert(ui.v.now!=old);pad(32768);pad(32768);assert(ui.v.now==old);
 pad(512);assert(ui.tab==1);pad(256);assert(ui.tab==0);
 pad(1);assert(ui.row==8);pad(2);assert(ui.row==0);
 for(int k=0;k<4;k++)pad(2);
 pad(8);assert(ui.v.now[ui.id()]>old[ui.id()]);pad(4);assert(alike(ui.v.now[ui.id()],old[ui.id()]));
 for(int i=0;i<SETTING_COUNT;i++){
  auto &s=SETTINGS[i];
  ui.v.change(i,s.flag?0:s.hi);
 }
 ui.start=ui.v;auto changed=ui.v.now;
 pad(16384);assert(ui.v.now==changed);clockNow+=4000;pad(16384);assert(ui.v.now==changed);
 pad(16384);assert(ui.v.now==from({}));assert(ui.v.all()==REALISTIC);
 std::ostringstream file;write_settings(file,ui.v);assert(Looks::read(file.str()).now==from({}));
 pad(32768);pad(32768);assert(ui.v.now==changed);
 command('R');command('U');assert(ui.v.now==changed);
ui.section(0);ui.confirm=0;
position={0,0};readMouse(1);left=true;readMouse(2);assert(ui.row==0&&!drag);left=false;readMouse(3);
position={100+2*rail,100+2*(Y+4*dy+15)};left=true;readMouse(4);assert(drag&&ui.row==4&&ui.v.now[ui.id()]==SETTINGS[ui.id()].lo);
position.x=3800;readMouse(5);assert(ui.v.now[ui.id()]==SETTINGS[ui.id()].hi);left=false;readMouse(6);assert(!drag);
hide=true;delta={300,550,0};readMouse(7);assert(mouse.relative);
left=true;delta={0,0,0};readMouse(8);assert(drag&&ui.row==4);
left=false;readMouse(9);delta.lZ=-120;readMouse(10);assert(ui.row==5);delta={};
hide=false;pin=true;readMouse(11);assert(mouse.relative);pin=false;readMouse(12);assert(!mouse.relative);
delta.lX=10;for(int k=0;k<6;k++)readMouse(13+k);assert(mouse.relative);
fg=0;float x=mouse.x;readMouse(22);assert(x==mouse.x);
pad(8192);assert(closed);
}
