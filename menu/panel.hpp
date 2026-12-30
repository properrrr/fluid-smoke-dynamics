#pragma once
#include "model.hpp"
namespace panel{
constexpr int W=760,H=604,Y=112,dy=42,L=205,rail=496,span=148;
constexpr unsigned bg=0x101421,white=0xf6f6ff,muted=0xa9b1cb,pink=0xff84b6,mint=0x64eed7,ink=0x102432,edge=0x30374d,hot=0x242d46;
struct UI: Model{
 bool dirty=false,error=false,controller=false; int confirm=0;
 std::string shortcut="Ctrl + Shift + S";
 template<class Canvas>void draw(Canvas& c){
 auto box=[&](int x,int y,int w,int h,int r,unsigned col){c.box(x,y,w,h,r,col);};
 auto txt=[&](int x,int y,int w,int h,std::string str,int size,unsigned col,int bold=0,int align=0){c.text(x,y,w,h,str.c_str(),size,col,bold,align);};
 box(0,0,W,H,18,0x47516c);box(1,1,W-2,H-2,17,bg);
 txt(24,11,310,44,"Smoke settings",27,white,1);
 box(282,18,185,31,10,0x193741);
 txt(282,18,185,31,"Live adjustments",14,mint,1,1);
 unsigned status=error?pink:dirty?muted:mint;
 box(506,19,10,10,5,status);
 txt(524,10,166,28,error?"Save failed":dirty?"Saving...":"Auto-save on",15,status,1);
 txt(506,35,185,18,shortcut,13,muted);
 box(699,15,39,36,9,hot);txt(699,12,39,38,"×",24,white,1,1);
 box(22,66,W-44,1,0,edge);
 txt(26,75,150,27,"CATEGORIES",13,muted,1);
 txt(L+12,74,290,29,titles[tab],18,white,1);
 txt(612,75,112,27,std::to_string(row+1)+"  /  "+std::to_string(size()),14,muted,1,2);
 box(190,85,1,401,0,edge);
 for(int t=0;t<tabs;t++){int y=Y+37*t;
  if(t==tab){box(17,y,157,34,8,0x193741);box(17,y+7,3,20,1,mint);}
  txt(30,y,142,34,titles[t],16,t==tab?mint:muted,t==tab);
 }
 auto eff=effectiveValues();
 for(int j=top;j<size()&&j<top+visible;j++){
  int i=page[tab][j],y=Y+dy*(j-top);bool sel=j==row;
  if(sel){box(L,y,525,38,8,hot);box(L,y+9,3,20,1,pink);}
  else box(L+11,y+39,501,1,0,0x1d2437);
  bool overridden=i>=0&&!alike(eff[i],v.now[i]);
  unsigned tone=overridden?pink:mint;
  txt(L+12,y,slider(i)?272:317,38,label(i),16,sel?white:0xd7ddef,sel);
  if(i>=0&&SETTINGS[i].flag){
   bool yes=v.now[i]>.5f;
   txt(598,y,60,38,yes?"On":"Off",15,yes?mint:muted,1,2);
   box(674,y+8,42,22,11,yes?mint:0x454d65);box(yes?697:677,y+11,16,16,8,yes?ink:white);
  }else if(slider(i)){
   auto&s=SETTINGS[i];float value=v.now[i];
   int w=int(span*std::clamp((value-s.lo)/(s.hi-s.lo),0.f,1.f));
   box(rail,y+17,span,5,2,0x404862);if(w)box(rail,y+17,w,5,2,tone);
   box(rail+w-6,y+13,12,12,6,sel?white:tone);
   char val[32];snprintf(val,sizeof val,"%.4g",value);txt(651,y,67,38,val,15,tone,1,2);
  }else{
   const char* val=i<0?styles[style(i)]:perf(i)?profiles[int(v.now[i])]:SETTINGS[i].names[int(v.now[i])];
   txt(527,y,22,38,"‹",23,muted,1,1);txt(548,y,148,38,val,16,tone,1,1);txt(695,y,22,38,"›",23,muted,1,1);
  }
 }
 if(size()>visible){box(738,Y,3,374,1,edge);box(738,Y+374*top/size(),3,374*visible/size(),1,muted);}
 box(17,488,158,32,8,confirm=='R'?0x53293f:0x283249);
 txt(17,488,158,32,confirm=='R'?"Confirm reset":"Return to default",15,confirm=='R'?pink:white,1,1);
 box(17,525,158,30,8,confirm=='U'?0x53293f:hot);
 txt(17,525,158,30,confirm=='U'?"Confirm undo":"Undo session",14,confirm=='U'?pink:muted,1,1);
 int i=id();
 std::string desc=help(i);
 if(i>=0&&!alike(v.now[i],eff[i])){
  char buf[160];snprintf(buf,sizeof buf,"Effective value %.4g. Choose Custom in Render profile or turn off Max Realism to use this setting.",eff[i]);desc=buf;
 }
 if(confirm=='R')desc="Reset all smoke settings to factory defaults? Repeat within 3 seconds to confirm. Undo restores your starting settings.";
 if(confirm=='U')desc="Undo all changes since opening this menu? Select Undo again to confirm.";
 if(error)desc="Settings could not be saved. Check that the INI is writable and has not changed outside this menu.";
 c.wrap(216,501,516,54,desc.c_str(),14,error?pink:muted);
 box(22,563,W-44,1,0,edge);
 txt(16,567,W-32,30,controller?"Hold View    /    LB RB   Category      D-pad   Adjust      X   Reset      Y   Undo      B   Close":
   "Click or drag to adjust     Wheel   Scroll     PgUp / PgDn   Category     Ctrl R   Reset     Ctrl U   Undo",14,muted,1,1);
 }
};
}
