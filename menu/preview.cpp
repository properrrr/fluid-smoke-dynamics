#include "panel.hpp"
#include <cassert>
#include <iostream>
using namespace panel;
struct Canvas {
 bool emit=false;
 void box(int x,int y,int w,int h,int r,unsigned col){
 assert(x>=0&&y>=0&&x+w<=W&&y+h<=H&&w>0&&h>0);
 if(emit)printf("<rect x='%d' y='%d' width='%d' height='%d' rx='%d' fill='#%06x'/>",x,y,w,h,r,col);}
 void text(int x,int y,int w,int h,const char* s,int size,unsigned col,int bold,int align){
 assert(x>=0&&y>=0&&x+w<=W&&y+h<=H&&s);
 if(!emit)return;
 printf("<text x='%d' y='%.1f' font-family='DejaVu Sans' font-size='%d' font-weight='%d' text-anchor='%s' fill='#%06x'>",x+(align==2?w:align==1?w/2:0),y+h*.5+size*.35,size,bold?600:400,align==2?"end":align==1?"middle":"start",col);
 for(;*s;s++)if(*s=='&')printf("&amp;");else if(*s=='<')printf("&lt;");else putchar(*s);
 printf("</text>");}
 void wrap(int x,int y,int w,int h,const char*s,int size,unsigned col){
 std::istringstream in(s);std::string line,word;
 while(in>>word){if(line.size()+word.size()>64){text(x,y,w,18,line.c_str(),size,col,0,0);line="";y+=18;}
 line+=(line.empty()?"":" ")+word;}
 text(x,y,w,18,line.c_str(),size,col,0,0);}
};
int main(){
 UI u;Canvas c;
 for(int t=0;t<tabs;t++){
 u.section(t);
 for(int i=0;i<u.size();i++){u.select(i);u.draw(c);auto old=u.v;u.change(1);u.draw(c);u.v=old;}
 }
 u.section(0);u.select(4);c.emit=true;
 printf("<svg xmlns='http://www.w3.org/2000/svg' width='760' height='604'>");u.draw(c);puts("</svg>");
}
