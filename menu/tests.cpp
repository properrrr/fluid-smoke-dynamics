#include <cassert>
#include <iostream>
#include "model.hpp"
using namespace panel;
int main(){
 Model a;bool seen[SETTING_COUNT]={};
 std::ifstream f("package/recommended/Fluid Smoke Dynamics.ini");assert(f);
 a.v=Looks::read(std::string(std::istreambuf_iterator<char>(f),{}));
 for(int t=0;t<tabs;t++){
  a.section(t);assert(a.size());std::cout<<titles[t]<<" "<<a.size()<<"\n";
  for(int j=0;j<a.size();j++){
   a.select(j);int i=a.id();assert(i>=-5&&i<(int)SETTING_COUNT);assert(j>=a.top&&j<a.top+visible);
   assert(a.label(i)&&a.help(i));
   if(i>=0){seen[i]=true;auto&s=SETTINGS[i];assert(s.flag||s.step>0);}
   auto save=a.v;
   for(int d:{1,-1})for(int k=0;k<7;k++){a.change(d);if(i>=0)assert(a.v.now[i]>=SETTINGS[i].lo&&a.v.now[i]<=SETTINGS[i].hi);}
   a.v=save;
  }
 }
 for(bool b:seen)assert(b);
 a.section(0);a.select(3);a.v.change(a.id(),0);
 for(int j:{4,3,2,1,0}){a.change(1);assert(a.v.now[a.id()]==j);auto values=a.effectiveValues();if(j)assert(alike(values[find("Resolution")],.7f-.1f*j));}
 a.select(4);a.change(1,.37f);std::ostringstream o;write_settings(o,a.v);auto b=Looks::read(o.str());
 for(size_t i=0;i<SETTING_COUNT;i++)assert(alike(a.v.now[i],b.now[i]));
 std::cout<<SETTING_COUNT<<" controls passed\n";
}
