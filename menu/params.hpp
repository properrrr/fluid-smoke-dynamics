// Settings and small math types shared by the renderer, the settings table and the menu plugin.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "grounds.hpp"
namespace smoke {
struct V{float x=0,y=0,z=0;};
inline V operator+(V a,V b){return{a.x+b.x,a.y+b.y,a.z+b.z};} inline V operator-(V a,V b){return{a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator*(V a,float s){return{a.x*s,a.y*s,a.z*s};} inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};} inline float len(V a){return std::sqrt(dot(a,a));}
// Which vehicle something belongs to: the game's whole 16-byte ID. Both halves count: different vehicles can have the same first half.
struct Id{uint64_t lo=0,hi=0;explicit operator bool()const{return lo||hi;}bool operator==(const Id&)const=default;};
struct IdHash{size_t operator()(const Id&i)const{return size_t((i.lo^(i.hi*0x9E3779B97F4A7C15ull)^(i.hi>>29))*0xBF58476D1CE4E5B9ull);}};
// How much of a tire rubs the road, compared with that of a normal car (all 1). wide, length: of the contact patch. load: its share of the weight, so how much smoke the same skid gives. size: radius of the wheel, 1 is 34 cm.
struct Patch{float wide=1,length=1,load=1,size=1;};
struct Tuning{ // same order as in the shader
 float EmissionRate=1.5f,SourceWidth=.85f,SourceLength=.85f,MaturationSeconds=.6f,MovingEmission=1.25f,SourcePulse=.18f,WheelSwirl=1.4f,WheelRadius=.38f,
 WheelSwirlWidth=.3f,WheelWake=1,Buoyancy=1.1f,HeatLifetime=2,UpperStart=.8f,UpperTransition=1.6f,UpperLift=.4f,LowerTurbulence=.55f,
 UpperTurbulence=1.35f,TurbulenceScale=1,MotionSpeed=1,Vorticity=1,LowerHalfLife=4.2f,UpperHalfLife=1.6f,AirDrag=1,WindX=0,
 WindY=0,TrafficStrength=1,SmokeOpacity=.85f,SmokeBrightness=1,ShadowStrength=1,BillowContrast=1,UpperErosion=.06f,DetailScale=1.05f,
 DetailStrength=1,FarStepScale=1,RenderDistance=80,FineRaySteps=112;};
struct Options{float resolution=.667f,warmUp=1.8f,curve=1.25f,sleeping=20,softness=.16f,jet=6.5f,climbing=.55f,growing=.05f,rolling_=1,body=1;bool debug=false;V colour{1,1,1};
 // 3.0
 float level=1,trim=1,gravity=1,speed=1,dispersion=3,expansion=.8f,spread=.18f,quality=1,dropoff=4,oldQuality=.35f,worldLight=1,reflections=1,budget=5;bool deband=true,maxReal=false;
 // 3.3: smoke per kind of ground as a share of asphalt (same order as Ground; asphalt itself is EmissionRate), wet roads, the game's wind
 float ground[GROUNDS]={1,.9f,.7f,.35f,.3f,0,0,0,0,0,0};float wetRoad=.25f,weather=1,roll=1,wake=1,linger=1,groundTint=3,sandTint=3,driveDust=1;bool noWet=true;
 // 3.6: haze that stays after a session, the smoke's shadow on the world, underglow
 float haze=1,hazeMinutes=5,underglow=1,glowShadow=1,maxLife=600;
 // 3.7: rubber left on the road keeps smoking: how much, and seconds until it has cooled
 float hotTrack=1,hotSeconds=8;
 // for slower graphics cards: 0 own settings, 1-4 presets; how far light is followed through the smoke in meters, and how finely
 float preset=0,lightLength=90,lightDetail=1;
 // how many other vehicles can make tire smoke at the same time
 float otherCars=6;
 // how strongly the kind of ground decides how its dust moves: gravel drops, dirt floats
 float dustWeight=1,sandWeight=1;
 // 3.8: tires smoke by their heat; every tire throws up dust, also a little from hard roads; the color comes from the track behind each tire, and is that of the soil on grass; smoke of other vehicles compared with the own one
 float sunStrength=1,sunFade=.5f;bool realSun=true /* the game's own sun and moon light the smoke */,gameLamps=false /* the lamps of the game's own list light the smoke: off, they flicker */,showCeilings=false,tireLog=false,closeUp=true,carShape=true,finder=true /* walls, roofs and ceilings are looked for; off: open air everywhere */,walls=true,tireHeat=true,allTiresDust=true,trackColor=true,soilUnderGrass=true;float roadDust=0,othersAmount=.6f,othersDust=1,warmth=0;
 // the look of smoke near the road and of smoke up high; in between it blends
 struct Layer{float density=1,brightness=1,edges=1;}low,high;
 // how layers of smoke add up (0 natural, 1 veil, 2 classic) and the brightest that smoke gets, as a share of white paper in the same light
 float layering=0,whitest=.6f;
 // dust of each kind of loose ground: how much, and how solid it looks. Dust is thinner than tire smoke
 struct Dust{float amount=1,density=.35f,linger=1;}dust[GROUNDS]={{},{},{},{},{},{1,.4f},{},{1,.45f},{1,.55f},{1,.4f},{1,.9f}};
 // How much the kind of ground decides how its dust moves, and how strongly that ground colors it. Sand has its own values. Snow always falls by its weight and stays white.
 float weight_of(Ground g)const{return g==SNOW?1.f:std::clamp(g==SAND?sandWeight:dustWeight,0.f,3.f);}float tint_of(Ground g)const{return g==SNOW?0.f:std::clamp(g==SAND?sandTint:groundTint,0.f,10.f);}};
// Share of the smoke that is left on a kind of ground. wet, snow: 0-1, from the game's weather.
// Rain turns loose ground into mud, snow covers everything, and a wet hard road keeps only the wet road share.
inline float wet_stop(Ground g,float wet,const Options&o){if(!o.noWet)return 1;if(g==MUD)return 0;float k=std::clamp((wet-.08f)/.17f,0.f,1.f);return 1-k*k*(3-2*k);} // No Smoke on Wet Ground
inline float ground_share(Ground g,float wet,float snow,const Options&o){
 auto mix=[](float a,float b,float k){return a+(b-a)*std::clamp(k,0.f,1.f);};float x=g==ASPHALT?1.f:o.ground[g];
 if(g<=WOOD)x*=mix(1,o.wetRoad,wet);else if(g==DIRT||g==SAND||g==GRAVEL||g==GRASS)x=mix(x,std::min(x,o.ground[MUD]),wet);
 x*=wet_stop(g,wet,o);return g==SNOW?x:mix(x,std::min(x,o.ground[SNOW]),snow*1.4f);}
 // How much loose ground flies up with the smoke and colors it, and the usual color of that ground.
// What the tires really touch. snow: 0-1, how much of it the game says lies on the ground.
inline Ground covered(Ground g,float snow){return snow>.5f?SNOW:g;}
inline float ground_dust(Ground g,float wet,float snow){if(g==SNOW)return .9f;static const float D[GROUNDS]={0,0,.1f,0,0,.9f,.6f,.9f,.55f,.4f,0};return D[g]*(1-.6f*std::clamp(wet,0.f,1.f))*(1-std::clamp(snow*1.4f,0.f,1.f));}
// Dust thrown up by a tire that simply rolls (0-1): dry loose ground only, more with speed, and more again when the tire slides or spins.
inline float drive_dust(Ground g,float wet,float snow,float speed,float slide,float road){static const float D[GROUNDS]={0,0,0,0,0,1,0,.85f,1.2f,.3f,0};const float amount=g<=WOOD?.25f*road:D[g];
 float v=std::clamp((speed-2.5f)/22,0.f,1.f),dry=std::clamp(1-wet*2.2f,0.f,1.f)*std::clamp(1-snow*2.f,0.f,1.f);const float roll=std::sqrt(v)*std::min(1.f,v*6),slip=std::clamp(slide,0.f,1.f);
 // Snow: nothing to dry. A rolling tire throws some up, one that slides or spins digs it out.
 if(g==SNOW)return .6f*roll+.8f*slip;
 // Dirt: a lot, rolling and even more when sliding. Sand: a lot when the tire digs through it, much less when it only rolls over it.
 if(g==DIRT)return dry*(.55f*roll+1.3f*slip);if(g==SAND)return dry*(.32f*roll+1.15f*slip);
 return amount*dry*std::min(1.f,.27f*roll+.5f*slip);}
// How heavy the dust of loose ground is: 0 hangs in the air, 1 drops right away.
inline float ground_weight(Ground g){static const float W[GROUNDS]={0,0,0,0,0,.12f,.9f,.5f,1,.65f,1};return W[g];}
inline V ground_color(Ground g){switch(g){case DIRT:return{.30f,.21f,.13f};case MUD:return{.20f,.14f,.09f};case SAND:return{.55f,.43f,.28f};case GRAVEL:return{.36f,.32f,.27f};case GRASS:return{.26f,.18f,.11f};case SNOW:return{.90f,.92f,.95f};default:return{.4f,.38f,.35f};}}
// Smoke Height: low stays under a foot, medium reaches the roof, high goes well above the car, uncapped as far as the wind takes it.
// All four are the same tires and the same source. What differs is how hot the smoke is and so how far it really rises.
// cell: height of the grid cells (Low needs flat ones), rise: pull from fresh heat, warm: how strongly the whole warm cloud climbs (m/s2), below 0 how firmly it stops at roof height, low: how much longer smoke near the ground lives, climb: fastest rise in m/s before mixing with the air holds it back, start: where the upper air begins.
struct Level{float cell,amount,heat,life,lift,top,rise,start,warm,climb,low;};
inline constexpr Level LEVELS[]={{.25f,.8f,.5f,1,0,.3f,.05f,1,0,1.1f,1},{1,.62f,1,1,.6f,8.3f,.6f,1,-3.f,1.1f,1},{1.35f,1.f,3.2f,1.8f,2.8f,13.f,1.6f,2,24.f,2.2f,1},{1.45f,1.25f,9.f,20.f,7.f,41.f,1.7f,2,36.f,2.2f,2.6f}};
}
