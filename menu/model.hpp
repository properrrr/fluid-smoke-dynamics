#pragma once
#include <vector>
#include <utility>
#include <algorithm>
#include "presets.hpp"
namespace panel {
using namespace smoke;
using std::string_view;
constexpr int visible=9;
constexpr const char* titles[]={"Overview","Tire smoke","Dust","Snow","Surfaces","Lighting","Motion","Vehicles","Performance","Advanced"};
constexpr int tabs=std::size(titles);
constexpr const char* profiles[]={"Custom","Ultra","Quality","Balanced","Performance"};
constexpr const char* styles[]={"Realistic","Dense","Classic","Custom","Mixed"};
constexpr int ALL=-1,TIRE=-2,DIRT=-3,SAND=-4,SNOW=-5;
inline int find(string_view key){for(int i=0;i<int(SETTING_COUNT);++i)if(SETTINGS[i].key==key)return i;return -100;}
inline int group(const Setting& s){
 string_view g=s.group,k=s.key;
 if(k=="Enabled"||k=="RemoveStockSmoke")return 0;
 if(g=="General"||g=="Tires and Car"||g=="Tires")return 7;
 if(g=="Ground")return 4;
 if(g=="Dust")return 2;
 if(g=="Snow")return 3;
 if(g=="Realism"||g=="Light and Color"||g=="Game Lighting"||k=="ShadowStrength")return 5;
 if(g=="Motion"||g=="Air Movement")return 6;
 if(g=="Performance"||g=="Quality"||k=="OldSmokeQuality"||k=="GpuBudget"||k=="SleepSeconds")return 8;
 if(g=="Rendering"||g=="Detail"||g=="Emission")return 9;
 return 1;
}
struct Model {
 Looks v,start;
 std::vector<int> page[tabs];
 int tab=0,row=0,top=0;
 Model(){
  v=Looks::read("");start=v;
  page[0]={find("Enabled"),find("RemoveStockSmoke"),ALL,find("PerformancePreset"),find("EmissionRate"),find("SmokeOpacity"),find("SmokeBrightness"),find("SmokeHeight"),find("OtherVehicles")};
  page[1]={TIRE};page[2]={DIRT,SAND};page[3]={SNOW};
  for(int i=0;i<int(SETTING_COUNT);++i){int g=group(SETTINGS[i]);if(g)page[g].push_back(i);}
 }
 int size()const{return int(page[tab].size());}
 int id()const{return page[tab][row];}
 void select(int r){row=(r+size())%size();top=std::clamp(top,std::max(0,row-visible+1),row);}
 void section(int t){tab=(t+tabs)%tabs;row=top=0;}
 int style(int i)const{return i==ALL?v.all():v.look[-i-2];}
 static bool perf(int i){return i==find("PerformancePreset");}
 static const char* label(int i){
  if(i<0)return i==ALL?"Overall look":PART_LABELS[-i-2];
  if(i==find("Enabled"))return "Smoke effects";
  if(perf(i))return "Render profile";
  return SETTINGS[i].label;
 }
 static const char* help(int i){
  if(i<0)return "Realistic, Dense or Classic. Choose Custom to return to your own sliders.";
  if(perf(i))return "Performance favors FPS. Ultra favors detail. Select Custom to use your saved rendering sliders.";
  return SETTINGS[i].help;
 }
 static bool slider(int i){return i>=0&&!SETTINGS[i].names&&!SETTINGS[i].flag;}
 Values effectiveValues()const{
  Conf c;for(size_t i=0;i<SETTING_COUNT;i++)set_value(SETTINGS[i],c,v.now[i]);return from(effective(c));
 }
 bool change(int dir,float fraction=-1){
  int i=id();
  if(i<0){int n=style(i);n=n==MIXED?(dir>0?0:OWN):(n+dir+LOOKS)%LOOKS;
   if(i==ALL)v.choose(n);else v.choose(n,-i-2);return true;}
  auto& s=SETTINGS[i];float old=v.now[i],n=old;
  if(s.flag)n=old>.5f?0:1;
  else if(s.names){int last=int(s.hi);n=(int(old)+(perf(i)?-dir:dir)+last+1)%(last+1);}
  else if(fraction>=0)n=s.lo+s.step*std::round(std::clamp(fraction,0.f,1.f)*(s.hi-s.lo)/s.step);
  else n=old+dir*s.step;
  v.change(i,n);return !alike(old,v.now[i]);
 }
};
}
