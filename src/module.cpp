// Fluid Smoke Dynamics: a VISE plugin (.asi).
//  - game side: reads the car, its wheels, nearby cars and the camera (VISE tick)
//  - image side: steps into the launcher's DLSS call and adds the simulated smoke
//  - stock tire smoke: replaced by an effect that does not exist, so the game shows nothing
//  - settings: Fluid Smoke Dynamics.ini, read again when it changes. Fluid Smoke Dynamics Menu.asi writes it from the standalone settings panel
#include "version.hpp"
#include <vise.hpp>
#include <vise_game.hpp>
#include "renderer.hpp"
#include "settings.hpp"
#include "wheels.hpp"
#include "real_lights.hpp"
#include "minhook/include/MinHook.h"
#include <mutex>
#include <thread>
#include <atomic>
#include <fstream>
#include <filesystem>
#include <unordered_map>
#include <cstdarg>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include "wheel_memory.hpp"
using namespace smoke;
#ifndef SMOKE_WAIT
#define SMOKE_WAIT 160 // quarter seconds to wait before trying the detour
#endif
namespace {
HMODULE own_dll;std::filesystem::path folder_;std::mutex jmx;
// Files are only touched by a thread of their own. Up to 3.9 the game waited for every line of the write_log and every look at the settings, and a busy disk or a virus scanner can take its time.
#ifdef SMOKE_TAP // test only: what reaches the file is noted in a second one
#define SMOKE_TAP_(l) do{char p_[600]{};GetEnvironmentVariableA("SMOKE_TAP",p_,600);std::ofstream t_(p_,std::ios::app);for(auto&x_:l)t_<<x_<<"\n";}while(0)
#else
#define SMOKE_TAP_(l) ((void)0)
#endif
std::condition_variable jcv,ends_cv;std::atomic<bool> changing{false}; /* the list of lines is being changed right now */ std::deque<std::string> lines;std::vector<std::function<void()>> errands;bool worker_ends=false;
// The threads of the mod. A closing game never says goodbye to its plugins (VISE keeps itself alive until the end on purpose), and a std::thread that is destroyed while it
// still counts as running ends the process with an error. So these are never destroyed: a closing game takes the threads along, and only a real shutdown waits for them.
real::Reader&real_lights=*new real::Reader; // the game's own lights, see real_lights.hpp
struct Threads{std::mutex m;std::thread files,waiter,starter;};Threads&threads=*new Threads;
std::mutex&write_mx=*new std::mutex; // one at a time writes to the file
void write_log(const char*f,...){char b[700];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);SYSTEMTIME t;GetLocalTime(&t);char h[32];snprintf(h,32,"%02d:%02d:%02d ",t.wHour,t.wMinute,t.wSecond);{std::lock_guard g(jmx);if(lines.size()<4000){std::string x=std::string(h)+b;changing=true;lines.push_back(std::move(x));changing=false;}}jcv.notify_one();}
void later(std::function<void()> f){{std::lock_guard g(jmx);errands.push_back(std::move(f));}jcv.notify_one();}
// A batch of lines stays in "batch" until it is in the file, so a game that closes in the middle of it can still write it.
std::deque<std::string>&batch=*new std::deque<std::string>;std::atomic<bool> writing{false};bool fresh=true;
void put_batch(){if(batch.empty())return;std::string all;for(auto&x:batch)all+=x+"\n";{std::ofstream o(folder_/L"Fluid Smoke Dynamics.log",fresh?std::ios::trunc:std::ios::app);o.write(all.data(),std::streamsize(all.size()));o.flush();}fresh=false;SMOKE_TAP_(batch);}
void work_off(){std::lock_guard w(write_mx);std::vector<std::function<void()>> e;{std::lock_guard g(jmx);changing=true;batch.swap(lines);writing=true;changing=false;e.swap(errands);}put_batch();writing=false;batch.clear();for(auto&x:e)try{x();}catch(...){}}
// While the process ends, all other threads are gone. Never waits: what a cut-off thread still held on to is left alone.
void last_words(){if(writing)put_batch();if(changing)return;batch.swap(lines);lines.clear();if(!batch.empty())put_batch();}
double seconds_now(){LARGE_INTEGER c,f;QueryPerformanceCounter(&c);QueryPerformanceFrequency(&f);return double(c.QuadPart)/double(f.QuadPart);}
// ---------------------------------------------------------------- settings
Conf conf;std::mutex cmx;std::atomic<uint32_t> off_no{0}; /* the same for the whole mod: off and on again starts from nothing */std::atomic<uint32_t> finder_no{0}; /* goes up whenever the search for walls and roofs is switched off, so nothing found before comes back, also after off and on in a pause */
void take_settings(const Conf&n){std::lock_guard k(cmx);if(!n.o.finder)finder_no++;if(!n.active)off_no++;conf=n;}
std::filesystem::file_time_type ini_seen{};
void read_settings(){static const auto p=settings_file(folder_);std::error_code e;auto t=std::filesystem::last_write_time(p,e);if(e||t==ini_seen)return;std::ifstream f(p);if(!f)return;
 Conf n=effective(parse_ini(f));ini_seen=t;take_settings(n);write_log("settings read%s",n.o.maxReal?" (MAX Realism)":"");}
void work(){for(;;){{std::unique_lock g(jmx);jcv.wait_for(g,std::chrono::seconds(1),[]{return worker_ends||!lines.empty()||!errands.empty();});if(worker_ends)break;}work_off();static double next=0;if(const double t=seconds_now();t>=next){next=t+1;try{read_settings();}catch(...){}}}work_off();}
// ---------------------------------------------------------------- game -> image exchange
// Camera rotation order 2 (ZXY), radians. FOV in degrees. Reverse Z as in upstream essai.cpp.
struct Pose {V rot{}; float fov=0,nearZ=.1f,farZ=5000;bool valid=false;};
struct Packet{Scene s;V cam;Pose pose;double t=0;uint64_t n=0;float rate=1;}; // rate: game time that passes per second on the clock
std::array<Packet,16> hist;uint64_t nb=0;std::mutex hmx;
std::atomic<double> drawn{-1e9},seen_eval{-1e9};std::atomic<bool> ready{false},broken{false};
// ---------------------------------------------------------------- game side
vise::Host host_(nullptr);vise_handle_t tick_h{};
std::unordered_map<const void*,uint64_t> hashes;long asked_=0;int64_t answer_ticks=0,longest_ticks=0;const char*longest_name=""; /* the one question that took longest in this frame */  /* waiting for the game to answer, in ticks of the processor clock */ // the names are all constants, so their address will do to find them again
uint64_t game_hash(const char*n){auto i=hashes.find(n);if(i!=hashes.end())return i->second;uint64_t h=0;const vise_host_api_v1*a=host_.get();if(a->resolve_native_name(a->ctx,{n,strlen(n)},&h)!=VISE_OK){h=0;write_log("game function not found: %s",n);}hashes[n]=h;return h;}
// Straight to VISE. Its own wrapper asks before every single call whether there are game functions at all; tick() has done that once for the whole frame.
template<class...A> bool call_game(const char*n,vise::NativeCall&c,const A&...a){const uint64_t h=game_hash(n);if(!h||!(vise::game::NativeInvoker::push_arg(c,a)&&...))return false;asked_++;const vise_host_api_v1*v=host_.get();const auto t0=std::chrono::steady_clock::now();const bool ok=v->invoke_native(v->ctx,h,&c.ctx)==VISE_OK;const int64_t took=(std::chrono::steady_clock::now()-t0).count();answer_ticks+=took;if(took>longest_ticks)longest_ticks=took,longest_name=n;return ok;}
template<class R,class...A> std::optional<R> ask_game(const char*n,const A&...a){vise::NativeCall c{};if(!call_game(n,c,a...))return std::nullopt;return vise::game::NativeInvoker::read_return<R>(c);}
template<class...A> void tell_game(const char*n,const A&...a){vise::NativeCall c{};call_game(n,c,a...);}
// ---- how long the game waits for this mod, part by part
enum Part{OWN_CAR,WALLS,NEAR_LIST,OTHER_CARS,THEIR_TIRES,PEOPLE,LAMPS,THE_REST,PARTS};const char*const PART_NAMES[PARTS]={"own car","walls","list of what is near","other cars","their tires","people and objects","lamps","rest"};
double real_now(){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();}
struct ScriptTime{double start=0,lap=0,answers=0,worst_answers=0,now_[PARTS]{},sum[PARTS]{},worst[PARTS]{},total=0,most=0,told=0,spike_told=0;long n=0,over=0,calls=0,most_calls=0;int cur=THE_REST,spikes=0;
 void begin(){start=lap=real_now();std::fill(now_,now_+PARTS,0.);cur=THE_REST;asked_=0;answer_ticks=longest_ticks=0;longest_name="";if(!told)told=start;}
 int to(int p){const double x=real_now();now_[cur]+=x-lap;lap=x;const int was=cur;cur=p;return was;}double used()const{return real_now()-start;}
 std::string list(const double*a,double k){std::string r;for(int p=0;p<PARTS;p++){char b[60];snprintf(b,sizeof b,"%s%s %.2f",p?", ":"",PART_NAMES[p],a[p]*k);r+=b;}return r;}
 void end(){to(THE_REST);const double ms=lap-start,ga=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::duration(answer_ticks)).count();answers+=ga;total+=ms;n++;calls+=asked_;most_calls=std::max(most_calls,asked_);for(int p=0;p<PARTS;p++)sum[p]+=now_[p];if(ms>most){most=ms;worst_answers=ga;std::copy(now_,now_+PARTS,worst);}
  if(ms>4){over++;if(lap-spike_told>10000&&spikes++<100){spike_told=lap;write_log("script spike: %.1f ms, %.1f of it waiting for %ld answers of the game, longest %.1f ms for %s (%s)",ms,ga,asked_,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::duration(longest_ticks)).count(),longest_name,list(now_,1).c_str());}}
  if(lap-told>60000){write_log("script time per frame: %.2f ms on average, %.1f ms at most, %ld of %ld frames over 4 ms; waiting for the game to answer: %.2f ms and %.0f questions on average, %.1f ms in the slowest frame",total/n,most,over,n,answers/n,double(calls)/n,worst_answers);write_log("  average: %s",list(sum,1./n).c_str());write_log("  slowest frame: %s",list(worst,1).c_str());told=lap;total=most=answers=worst_answers=0;n=over=calls=most_calls=0;std::fill(sum,sum+PARTS,0.);std::fill(worst,worst+PARTS,0.);}}}script;
struct In{int was;In(Part p):was(script.to(p)){}~In(){script.to(was);}};
// Slow jobs, such as listing what is near, take turns: one per frame, and in a frame that is still short.
bool slow_done=false;bool my_turn(double&next,double every,double t){if(t<next||slow_done||(script.used()>1.2&&t<next+every))return false;slow_done=true;next=t+every;return true;}
using Ent=vise::NativeHandle;V vv(vise::Vec3 a){return{a.x,a.y,a.z};}bool bon(V a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
static_assert(sizeof(Ent)==sizeof(Id));Id key_of(Ent e){return{e.lo,e.hi};} // all 16 bytes: up to 3.9 only the first 8 counted, and vehicles that have those in common were taken for one
bool same_entity(Ent a,Ent b){return !memcmp(&a,&b,sizeof a);}
uint32_t jo(const char*s){return vise::game::joaat32(s);}
struct Bounds{V lo{-.95f,-2.3f,-.6f},hi{.95f,2.3f,.8f};bool wheels=true,leans=false;Make make;}; // leans: it has two wheels, one behind the other. make: what the game says it is, see tire_patch
Bounds&bounds_(uint64_t model_){static std::unordered_map<uint64_t,Bounds> m;auto i=m.find(model_);if(i!=m.end())return i->second;if(m.size()>400)m.clear();Bounds g;vise::game::AlignedVec3 a,b;tell_game("MISC::GET_MODEL_DIMENSIONS",model_,&a,&b);
 V x=vv(a.to_vec3()),y=vv(b.to_vec3());if(bon(x)&&bon(y)&&y.x-x.x>.12f&&y.x-x.x<90&&y.y-x.y>.6f&&y.y-x.y<120&&y.z-x.z>.2f&&y.z-x.z<40){g.lo=x;g.hi=y;}
 if(ask_game<bool>("VEHICLE::IS_THIS_MODEL_A_BOAT",model_).value_or(false)||ask_game<bool>("VEHICLE::IS_THIS_MODEL_A_TRAIN",model_).value_or(false))g.wheels=false;
 g.make.bicycle=ask_game<bool>("VEHICLE::IS_THIS_MODEL_A_BICYCLE",model_).value_or(false);g.make.bike=!g.make.bicycle&&ask_game<bool>("VEHICLE::IS_THIS_MODEL_A_BIKE",model_).value_or(false);g.make.quad=ask_game<bool>("VEHICLE::IS_THIS_MODEL_A_QUADBIKE",model_).value_or(false);g.leans=g.make.bike||g.make.bicycle;g.make.plane=ask_game<bool>("VEHICLE::IS_THIS_MODEL_A_PLANE",model_).value_or(false);g.make.heli=ask_game<bool>("VEHICLE::IS_THIS_MODEL_A_HELI",model_).value_or(false);
 g.make.width=g.hi.x-g.lo.x;g.make.length=g.hi.y-g.lo.y;return m[model_]=g;}
bool measure(Ent e,Vehicle&v,Bounds&g,bool known=false){ // known: g already holds the size of this one
 auto p=ask_game<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",e,true),f=ask_game<vise::Vec3>("ENTITY::GET_ENTITY_FORWARD_VECTOR",e),s=ask_game<vise::Vec3>("ENTITY::GET_ENTITY_SPEED_VECTOR",e,false);
 if(!p||!f||!s)return false;V a=vv(*p),b=vv(*f),c=vv(*s);if(!bon(a)||!bon(b)||!bon(c)||len(c)>150)return false;float l=std::sqrt(b.x*b.x+b.y*b.y);if(l<.25f)return false;
 v.forward={b.x/l,b.y/l,0};v.rightward={v.forward.y,-v.forward.x,0};v.velocity=c;v.rise=b.z/l;if(!known)g=bounds_(ask_game<uint64_t>("ENTITY::GET_ENTITY_MODEL",e).value_or(0));
 v.halfWidth=std::clamp((g.hi.x-g.lo.x)*.5f*.86f,.3f,1.6f);v.halfLength=std::clamp((g.hi.y-g.lo.y)*.5f*.95f,.6f,6.f);v.halfHeight=std::clamp((g.hi.z-g.lo.z)*.5f*.72f,.35f,1.5f);
 V m=(g.lo+g.hi)*.5f;v.center=a+v.rightward*m.x+v.forward*m.y+V{0,0,m.z};return true;}
// ---------------------------------------------------------------- day and night
float night_=0;double t_sky=0;
// How dark it is, 0 to 1, from the clock and the times of sunrise and sunset, all given by the game.
void sky(double t){if(t<t_sky)return;t_sky=t+1;auto h=ask_game<int32_t>("CLOCK::GET_CLOCK_HOURS"),m=ask_game<int32_t>("CLOCK::GET_CLOCK_MINUTES");if(!h||!m||*h<0||*h>23||*m<0||*m>59)return;
 float a=ask_game<float>("CLOCK::_GET_SUNRISE_TIME").value_or(6.f),b=ask_game<float>("CLOCK::_GET_SUNSET_TIME").value_or(18.f);if(!(a>3&&a<10))a=6;if(!(b>15&&b<23))b=18;
 float x=(float(*h)+float(*m)/60-a)/(b-a),an=x*3.14159265f,el=x>-.3f&&x<1.3f?std::sin(an):-1.f;night_=std::clamp((.06f-el)/.18f,0.f,1.f);}
// ---------------------------------------------------------------- ground, wheel spin and weather
// The ground lookup takes: position, include flags, exclude flags, then where to put the height, the material and its flags
// (VISE reference, law-peds-world-1.0.2.1.md). The include flags are not documented, so the first set that names a known material is kept.
struct GroundInfo{float z=0;Ground g=ASPHALT;bool sure=false,puddle=false;};int ground_try=0;bool ground_ok=false,ground_failed=false;
static const uint32_t INC_GROUND[]={0,1,0x7F,0x1FF,0x7FFFFFFF};
GroundInfo ground_under(V p){const auto&INC=INC_GROUND;GroundInfo r;if(ground_failed)return r;static std::unordered_map<uint32_t,int> par=[]{std::unordered_map<uint32_t,int> m;for(int i=0;i<(int)std::size(MATERIALS);i++)m[jo(MATERIALS[i].name)]=i;return m;}();
 for(;;){alignas(16) float z[4]{};alignas(16) uint32_t mat[4]{},fl[4]{};bool ok=false;
  try{ok=ask_game<bool>("MISC::_GET_GROUND_Z_AND_MATERIAL_FOR_3D_COORD",vise::Vec3{p.x,p.y,p.z},INC[ground_try],0u,(float*)z,(uint32_t*)mat,(uint32_t*)fl).value_or(false);}catch(...){ground_failed=true;write_log("ground lookup failed: every ground counts as asphalt");return r;}
  int i=-1;if(ok&&mat[0]){if(auto f=par.find(mat[0]);f!=par.end())i=f->second;}
  if(i>=0){if(!ground_ok){ground_ok=true;write_log("ground lookup works (flags 0x%X)",INC[ground_try]);}r.g=MATERIALS[i].kind;r.sure=true;r.z=z[0];if(!strcmp(MATERIALS[i].name,"LIQ_PUDDLE")||!strcmp(MATERIALS[i].name,"LIQ_WATER")){r.g=ASPHALT;r.puddle=true;}static std::unordered_map<int,bool> vu;if(!vu[i]&&vu.size()<80){vu[i]=true;write_log("ground: %s, counts as %s",MATERIALS[i].name,GROUND_NAMES[r.g]);}return r;}
  if(ok&&mat[0]){static std::unordered_map<uint32_t,bool> vu;if(!vu[mat[0]]&&vu.size()<20){vu[mat[0]]=true;write_log("unknown ground material 0x%08X (flags 0x%X)",mat[0],INC[ground_try]);}}
  if(ground_ok)return r;static int rates=0;if(++rates<20)return r;rates=0;
  if(++ground_try>=(int)std::size(INC)){ground_failed=true;write_log("ground lookup gives no known material: every ground counts as asphalt");return r;}}}
// Is there a bridge, roof or tunnel above? Asks the same lookup from higher up: under cover it finds something well above the road.
bool under_cover(V p,const GroundInfo&road_){if(!ground_ok||ground_failed||!road_.sure||std::abs(road_.z-p.z)>1.5f)return false;
 for(float h:{7.f,20.f,45.f}){alignas(16) float z[4]{};alignas(16) uint32_t mat[4]{},fl[4]{};if(ask_game<bool>("MISC::_GET_GROUND_Z_AND_MATERIAL_FOR_3D_COORD",vise::Vec3{p.x,p.y,p.z+h},INC_GROUND[ground_try],0u,(float*)z,(uint32_t*)mat,(uint32_t*)fl).value_or(false)&&z[0]>road_.z+2.6f&&z[0]<road_.z+h+1)return true;}return false;}
int found_walls=0;
// All questions of the kind "what stands between here and there" go through one place (rays.hpp), so what answers for one use is used for the others as well.
Rays rays;
Looked ask_ray(Rays::Use u,V a,V b,const Ent&own,double after){
 return rays.ask(u,a,b,after,[&](const Rays::Way&w,V a_,V b_)->int32_t{return ask_game<int32_t>(w.later?"SHAPETEST::START_SHAPE_TEST_LOS_PROBE":"SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE",vise::Vec3{a_.x,a_.y,a_.z},vise::Vec3{b_.x,b_.y,b_.z},w.flags,own,w.option).value_or(0);},
  [&](int32_t id,Looked&got)->int{int32_t hit=0;vise::game::AlignedVec3 p{},n{};vise::NativeHandle e{};const int st=ask_game<int32_t>("SHAPETEST::GET_SHAPE_TEST_RESULT",id,&hit,&p,&n,&e,false).value_or(0);if(st!=2)return st;got=Looked(std::nullopt);if(!hit)return 2;
   const V hp{p.x,p.y,p.z},hn{n.x,n.y,n.z};if(!bon(hp)||!bon(hn)||len(hp-a)>len(b-a)+1)return 0;
   if(e.valid()&&(ask_game<bool>("ENTITY::IS_ENTITY_A_VEHICLE",e).value_or(false)||ask_game<bool>("ENTITY::IS_ENTITY_A_PED",e).value_or(false))){if(u==Rays::ROOFS&&b.z-a.z>3)got.kind=Looked::LATER;return 2;}   // those move, and have their own place in the simulation. Whether there is a roof above a truck stays open.
   got=Looked(RayHit{hp,hn});return 2;});}
// Solid things around the car and its smoke. No answer is no gap: what was found stays until the game says otherwise. Works without any ceiling.
struct WallWatch{WallFinder f;double smoked=-1e9,ran=-1e9,again=-1;bool turn_=false;V made{};float made_z=0;int first=0;};std::unique_ptr<WallWatch> wall_watch=std::make_unique<WallWatch>();
void walls(Scene&s,const Ent&own,const Options&o,double t,bool smoky){auto&[f,smoked,ran,again,turn_,made,made_z,first]=*wall_watch;static bool told=false;s.walls.clear();if(!o.finder||!o.walls||t<again)return;
 for(float x:s.slide_)if(x>.02f)smoked=t,made=s.own_car.center,made_z=s.ground_;if(t-smoked>15&&!(smoky&&t-smoked<600))return;if(t-ran>8)f.forget();if(t-ran>1)rays.rested(Rays::WALLS);const bool begin=t-ran>.5;ran=t;
 // All around in a fifth of a second at speed; a car that stays where it is has already seen what stands there. The first look around is spread over a few frames, and there is a limit to the time: less in a frame that is already slow, never none.
 if(begin)first=WallFinder::DIRS;const float v=len(s.own_car.velocity);int n=first>0?8:v<.5f?1:std::clamp(int(3+v*.3f),3,8);first=std::max(0,first-n);rays.now=t;rays.use[Rays::WALLS].left=n*4;
 const bool behind=len(made-s.own_car.center)>6&&len(made-s.own_car.center)<60;turn_=behind&&!turn_;const V at=turn_?made:s.own_car.center;const float z=turn_?made_z:s.ground_;const double most=std::clamp((1.7-script.used())*.3,.04,.2); // the smoke the car left behind is looked around as well, every other frame
 try{const double from=script.used();const auto ray=[&,&f=f](V a,V b){return ask_ray(Rays::WALLS,a,b,own,f.again?-1e9:t);};do f.sweep(ray,at,z,s.slope_,1);while(--n>0&&script.used()-from<most);}catch(...){again=t+5;static int k=0;if(k++<5)write_log("walls: an error while asking, next try in 5 s");}
 if(!told&&rays.use[Rays::WALLS].ever){told=true;write_log("walls are read (%s)",Rays::WAYS[rays.use[Rays::WALLS].way].name);}
 f.leave(s.own_car.center,made);f.list(s.walls,s.own_car.center);found_walls=(int)f.all.size();}
// Roofs, openings and walls of the buildings around (air.hpp). Only while there is smoke. Everything counts for these rays, also glass: a window is closed until it is broken.
std::atomic<float> look_x{0},look_y{0};AirMap building;
// The way without rays: the ground lookup, asked from higher and higher up. Under a roof it finds something above. First roughly whether there is anything, then in small steps from just above the car, so that the lowest ceiling is found and not the roof of the house.
// It only sees the top of a ceiling. Its underside lies somewhere between that and the last height from which the floor was still seen, and that lower one counts: smoke must not rise to where nothing is known.
Looked roof_from_above(V a,V b){if(!ground_ok||ground_failed)return{};if(std::abs(b.z-a.z)<1)return Looked(std::nullopt);
 const auto top=[&](float h)->float{alignas(16) float z[4]{};alignas(16) uint32_t mat[4]{},fl[4]{};return ask_game<bool>("MISC::_GET_GROUND_Z_AND_MATERIAL_FOR_3D_COORD",vise::Vec3{a.x,a.y,a.z+h},INC_GROUND[ground_try],0u,(float*)z,(uint32_t*)mat,(uint32_t*)fl).value_or(false)&&z[0]>a.z+.2f&&z[0]<a.z+h+1?z[0]:-1e9f;};
 return climb(a,top);}
void rays_told(double t,V car,bool backup){static double told=-1;static int turned[2]{};static int said=0;if(told<0)told=t;
 for(int u=0;u<2;u++){auto&s=rays.use[u];if(const bool more=s.turned>turned[u];s.turned!=turned[u]){turned[u]=s.turned;if(more&&said++<20)write_log("%s: no answer (last result %d), now asking %s",u?"walls":"roofs",s.status,Rays::WAYS[s.way].name);}}
 if(t-told<60)return;told=t;auto&r=rays.use[0].now;auto&w=rays.use[1].now;if(!r.asked&&!w.asked)return;char c[80];if(const auto z=building.ceiling(car+V{0,0,1}))snprintf(c,sizeof c,"ceiling %.1f m above the road at my car",*z-car.z);else snprintf(c,sizeof c,"no ceiling above my car");
 write_log("rays in the last minute, asked/answered/late/failed: roofs %ld/%ld/%ld/%ld (%s), walls %ld/%ld/%ld/%ld (%s); %d squares with a ceiling, %d pieces of wall; %s%s",r.asked,r.answered,r.late,r.failed,Rays::WAYS[rays.use[0].way].name,w.asked,w.answered,w.late,w.failed,Rays::WAYS[rays.use[1].way].name,building.known+building.lows,found_walls,c,backup?"; roofs come from the ground lookup now":"");r=w={};}
// Once in a session, when the rays are silent or Show Ceilings is on: every way to ask, once down to the road and once up, with and without the own car left out, one per frame. Only for the log. Also what the game says about the place: inside a building or not.
void ray_test(const Ent&own,V here){static int no=0,waits=0;static int32_t id=0;static bool open=false;constexpr int ALL=Rays::NW*4;if(no>ALL)return;try{
 if(!no){const auto in=ask_game<int32_t>("INTERIOR::GET_INTERIOR_FROM_ENTITY",own);const auto out=ask_game<bool>("INTERIOR::IS_COLLISION_MARKED_OUTSIDE",vise::Vec3{here.x,here.y,here.z+1});write_log("ray test: the game says interior %d, marked as outside: %s. The road is 1.2 m below the start of each ray down",in.value_or(-1),!out?"no answer":*out?"yes":"no");no=1;return;}
 const int k=no-1,w=k/4;const bool up=k&1,bare=k&2;const auto&way=Rays::WAYS[w];const V a=here+V{0,0,up?1.9f:1.2f},b=here+V{0,0,up?46.f:-1.5f};if(k>=ALL){no=ALL+1;return;}
 if(!open){vise::NativeHandle none{};id=ask_game<int32_t>(way.later?"SHAPETEST::START_SHAPE_TEST_LOS_PROBE":"SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE",vise::Vec3{a.x,a.y,a.z},vise::Vec3{b.x,b.y,b.z},way.flags,bare?none:own,way.option).value_or(0);open=true;waits=0;}
 int32_t hit=0;vise::game::AlignedVec3 p{},n{};vise::NativeHandle e{};const int st=id?ask_game<int32_t>("SHAPETEST::GET_SHAPE_TEST_RESULT",id,&hit,&p,&n,&e,false).value_or(-1):-2;if(st==1&&waits++<30)return;
 write_log("ray test %s, flags %d option %d, %s, %s: number %d, result %d after %d frames, hit %d at %.2f m, slope %.2f",way.later?"later":"at once",way.flags,way.option,up?"up":"down",bare?"nothing left out":"own car left out",id,st,waits,hit,hit?std::abs(p.z-a.z):0.f,n.z);open=false;no++;}catch(...){no=ALL+1;write_log("ray test: an error, given up");}}
struct RoofWatch{double again=-1,cost=.02,ran=-1e9,since=-1e9,probed=-1e9;V kept{};bool keeps=false,backup=false;}roof_watch;
void air_around(Scene&s,const Ent&own,const Options&o,double t,bool smoky,bool all){auto&[again,cost,ran,since,probed,kept,keeps,backup]=roof_watch;static bool told_=false;s.air=nullptr;if(!o.finder||!o.walls){s.closed=0;s.guessed=false;return;}if(t<again)return;
 const V here{s.own_car.center.x,s.own_car.center.y,s.ground_};rays_told(t,here,backup);if(!smoky)return; // what was found stays known: the squares are fixed to the world, and go when the car is far away
 const double gap=t-ran;if(gap>3)keeps=false,rays.rested(Rays::ROOFS);ran=t;
 // The smoke of a closed place stays there while the player is near. Further away, it is dropped as soon as nobody looks that way.
 if(keeps){const V d=kept-here;const float l=len(d);const bool behind=d.x*look_x+d.y*look_y<0;if(l>70||(l>38&&behind))keeps=false;}
 if(!keeps&&(!building.any||std::abs((building.ox+AirMap::N/2)*AirMap::S-here.x)>9||std::abs((building.oy+AirMap::N/2)*AirMap::S-here.y)>9))building.center(here); // the squares already known stay
 std::vector<V> seeds{here};if(keeps)seeds.push_back(kept);if(all)for(auto&v:s.others)for(auto&p:v.tires)if(p.slide_>.02f){seeds.push_back({p.p.x,p.p.y,p.p.z-.22f});break;}
 // Some rays for roofs every time, however little of the script's time is left; more at few frames per second, where there are fewer turns.
 const double free=1.7-script.used();const int budget=std::max(3,free<=.05?0:std::clamp(int(std::min(free,.3)/std::max(cost,.004)),1,int(16*std::clamp(gap*60,1.,3.))));rays.now=t;rays.use[Rays::ROOFS].left=budget;
 const auto ground=[&](V p)->std::optional<float>{const GroundInfo q=ground_under(p);if(!q.sure)return std::nullopt;return q.z;};
 try{const double a=seconds_now();
  // Rays stay silent: the ground lookup tells where the roofs are, and a few rays go on asking.
  s.guessed=false;if(o.showCeilings||rays.silent(Rays::ROOFS))ray_test(own,here);if(rays.silent(Rays::ROOFS)&&ground_ok){s.guessed=true;if(!backup){backup=building.weak=true;static int k=0;if(k++<12)write_log("roofs: rays give no answer (last result %d). Until they do, the ground lookup is asked from above",rays.use[0].status);}
   if(t-probed>.25){probed=t;for(int i=0;i<2;i++){const V p=here+V{i*.7f,0,1.7f};ask_ray(Rays::ROOFS,p,p+V{0,0,45},own,t-3);}}building.update(seeds,s.wind_,budget,t,[&](V a_,V b_){return roof_from_above(a_,b_);},ground);}
  else{if(backup){backup=building.weak=false;building.sure();static int k=0;if(k++<12)write_log("roofs: rays answer again (%s)",Rays::WAYS[rays.use[0].way].name);}building.update(seeds,s.wind_,budget,t,[&](V a_,V b_){return ask_ray(Rays::ROOFS,a_,b_,own,building.fresh);},ground);}
  if(building.rays>3)cost+=((seconds_now()-a)*1000/building.rays-cost)*.05;}catch(...){again=t+5;static int k=0;if(k++<5)write_log("roofs: an error while asking, next try in 5 s. What was found stays");}
 if(!told_&&rays.use[Rays::ROOFS].ever){told_=true;write_log("roofs are read (%s)",Rays::WAYS[rays.use[0].way].name);}
 s.air=building.out;const float c=building.closedness,x=std::clamp((c-.05f)/.25f,0.f,1.f);s.closed=x*x*(3-2*x);
 if(c>.2f&&!keeps&&building.roofed>1){keeps=true;kept=here;} /* the first place under a roof that holds smoke */
 static int left=30;static float told=-1;static int told_n=0;if(left>0&&s.air&&building.roofed&&t-since>4&&(std::abs(c-told)>.15f||std::abs(building.roofed-told_n)>12)){since=t;left--;told=c;told_n=building.roofed;write_log("under a roof: %d squares of 3 m, its air is replaced every %.0f s, closed %.2f, %.3f ms for each ray",building.roofed,1/std::max(building.exchange,1e-4f),c,cost);}}
float throttle(){static const int32_t a=(int32_t)jo("INPUT_VEH_ACCELERATE");static bool vu=false;float x=ask_game<float>("PAD::GET_CONTROL_NORMAL",0,(uint32_t)a).value_or(0.f);if(!(x>=0&&x<=1))x=0;if(x>.1f&&!vu){vu=true;write_log("throttle is read");}return vu?x:.75f;}
struct Weather{V wind_{};float gust=0,rain=0,wetness=0,snowing=0;};
// Wind speed and rain come from game functions. No function gives the wind's direction; the game keeps it in memory at a place VISE's
// reference documents for this version. It is only used while it agrees with the wind speed function, so a different version is harmless.
Weather read_weather(double t){static Weather m;static double quand=0;static float moy=0;static int agreement=0;if(t<quand)return m;quand=t+.1;
 float v=ask_game<float>("MISC::GET_WIND_SPEED").value_or(0.f);if(!(v>=0&&v<60))v=0;float r=ask_game<float>("MISC::GET_RAIN_LEVEL").value_or(0.f),fl=ask_game<float>("MISC::_GET_RAIN_PUDDLE_LEVEL").value_or(0.f);auto k=[](float x){return x>=0&&x<=1?x:x>1&&x<10?1.f:0.f;};m.rain=k(r);m.wetness=std::max(k(r),k(fl));m.snowing=k(ask_game<float>("MISC::GET_SNOW_LEVEL").value_or(0.f));
 V d{};static const uint8_t*b=(uint8_t*)GetModuleHandleW(nullptr);static const size_t size_of_=((IMAGE_NT_HEADERS*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew))->OptionalHeader.SizeOfImage;const size_t ou=0x09FEFFC0;
 if(ou+16<=size_of_){MEMORY_BASIC_INFORMATION q;if(VirtualQuery(b+ou,&q,sizeof q)&&q.State==MEM_COMMIT&&!(q.Protect&(PAGE_NOACCESS|PAGE_GUARD))){float f[4];memcpy(f,b+ou,16);V x{f[0],f[1],f[2]};if(bon(x)&&std::isfinite(f[3])&&std::abs(len(x)-1)<.03f&&v>.05f&&std::abs(f[3]-v)<.1f+v*.15f)d=x;}}
 agreement=std::clamp(agreement+(len(d)>0?1:-1),-20,20);static V dir{.8f,.6f,0};if(agreement>=10&&len(d)>0){d.z=0;if(len(d)>.3f)dir=d*(1/len(d));}
 static bool said=false;if(!said&&std::abs(agreement)==20&&v>.05f){said=true;write_log("wind %.1f m/s, direction %s; rain %.2f, wet road %.2f, snow %.2f",v,agreement>0?"from the game":"not found, blowing north-east",m.rain,m.wetness,m.snowing);}
 moy+=(v-moy)*.05f;m.gust=std::clamp(std::abs(v-moy)/std::max(1.f,moy)*1.5f+.25f*std::min(1.f,v/6),0.f,1.f);m.wind_=dir*v;return m;}
Ent ma{};bool ai=false;std::array<int,4> os{};V slope_;float air=0;std::vector<Ent> around;double t_list=0,t_van=-1e9;bool van_pose=false;Scene latest;bool a_last=false;double t_game=0;
const char*VAN[]={"wheel_burnout_hard","wheel_burnout_hard_bike","wheel_burnout_hard_open","wheel_burnout_hard_open_lrg","wheel_fric_generic_hard","wheel_fric_generic_hard_dusty"};
void vanilla(bool hide){for(auto n:VAN){int32_t h=(int32_t)jo(n);tell_game("GRAPHICS::RESET_PARTICLE_FX_OVERRIDE",h);if(hide)tell_game("GRAPHICS::SET_PARTICLE_FX_OVERRIDE",h,(int32_t)jo("fluid_smoke_no_effect"));}
 if(hide!=van_pose)write_log(hide?"stock tire smoke hidden":"stock tire smoke restored");van_pose=hide;}
// People and loose objects. The lookup's type numbers for them are not documented (2 = vehicles is), so the first find is checked and written to the write_log.
struct SmallObject{Ent e;bool people;float r,h,z;V p,v;bool rides=false;double due=0,rides_at=0;};std::vector<SmallObject> smalls;
void listSmall(V p,int k){static bool said[2]{};static std::unordered_map<Id,SmallObject,IdHash> known[2];auto&kn=known[k];if(kn.size()>600)kn.clear();std::vector<SmallObject> was;was.swap(smalls);for(auto&q:was)if(q.people==(k==1))smalls.push_back(q);
  auto set=ask_game<int32_t>("ITEMSETS::CREATE_ITEMSET",true);if(!set)return;ask_game<int32_t>("ENTITY::_GET_ENTITIES_NEAR_POINT",vise::Vec3{p.x,p.y,p.z},22.f,*set,k?3:1);
  int n=std::min(ask_game<int32_t>("ITEMSETS::GET_ITEMSET_SIZE",*set).value_or(0),30),kept_all=0;for(int i=0;i<n&&smalls.size()<40;i++){auto it=ask_game<int32_t>("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET",i,*set);if(!it)continue;
   auto e=k?ask_game<Ent>("MISC::_GET_OBJECT_FROM_INDEXED_ITEM",*it):ask_game<Ent>("MISC::_GET_PED_FROM_INDEXED_ITEM",*it);if(!e||!e->valid())continue;const Id id=key_of(*e);auto f=kn.find(id);
   if(f==kn.end()){SmallObject q{*e,k==0,.28f,.9f,0};bool ok=ask_game<bool>("ENTITY::IS_ENTITY_A_PED",*e).value_or(false)==(k==0);if(ok&&k){vise::game::AlignedVec3 a,b;tell_game("MISC::GET_MODEL_DIMENSIONS",ask_game<uint64_t>("ENTITY::GET_ENTITY_MODEL",*e).value_or(0),&a,&b);V x=vv(a.to_vec3()),y=vv(b.to_vec3()),d=y-x;ok=bon(x)&&bon(y)&&d.x>=.1f&&d.y>=.1f&&d.z>=.1f&&d.x<=3&&d.y<=3&&d.z<=4;if(ok){q.r=std::clamp((d.x+d.y)*.25f,.1f,1.2f);q.h=d.z*.5f;q.z=(x.z+y.z)*.5f;}}if(!ok)q.r=-1;f=kn.emplace(id,q).first;}
   if(f->second.r<0)continue;SmallObject q=f->second;for(auto&o:was)if(same_entity(o.e,*e)){q=o;break;}smalls.push_back(q);kept_all++;}
  tell_game("ITEMSETS::DESTROY_ITEMSET",*set);if(kept_all&&!said[k]){said[k]=true;write_log(k?"objects stir the smoke (%d near)":"people stir the smoke (%d near)",kept_all);}}
// Where they are now. Those that move are asked again every other frame, the rest a few times a second; in between they keep going the way they went.
void movers(Scene&s,float dt,double t){int asked=0;for(auto&q:smalls){q.p=q.p+q.v*dt;if(t>=q.due&&asked<8){asked++;if(q.people&&t>=q.rides_at){q.rides_at=t+.6;q.rides=ask_game<bool>("PED::IS_PED_IN_ANY_VEHICLE",q.e,false,false,false).value_or(true);}
   auto v=q.rides?std::nullopt:ask_game<vise::Vec3>("ENTITY::GET_ENTITY_SPEED_VECTOR",q.e,false),p=v?ask_game<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",q.e,true):std::nullopt;if(!p||!bon(vv(*p))||!bon(vv(*v))){q.v={};q.due=t+.3;continue;}q.p=vv(*p);q.v=vv(*v);const float l=len(q.v);q.due=t+(l>.25f?.03:.15);if(l>60)q.v={};}
  if(q.rides||len(q.v)<=.25f)continue;Mover m;m.center=q.p+V{0,0,q.z};m.velocity=q.v;m.radius_=q.r;m.halfHeight=q.h;s.movers.push_back(m);}}
// Is a person or an animal under this tire? at: where it touches the ground. Asked for each tire on its own, and only when someone is close by.
// First a line from the hub down to the road: what it meets is what the tire stands on. A tire is wider than a line, so the bones of whoever lies there count as well.
std::optional<V> bone_where(Ent e,int b);
struct Bones{Ent e;double t=-1e9;int no[7]{-2,-2,-2,-2,-2,-2,-2};V at[7];bool there[7]{};};std::vector<Bones> lying;
bool on_body(const Ent&car,V at,double t){for(auto&q:smalls){if(!q.people||q.rides)continue;const V d=q.p-at;if(d.x*d.x+d.y*d.y>1.7f*1.7f||std::abs(d.z)>1.3f)continue;static bool said=false;auto yes=[&](const char*how){if(!said){said=true;write_log("a tire is on a person or animal: no smoke there (%s)",how);}return true;};
  bool sure=false;if(auto id=ask_game<int32_t>("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE",vise::Vec3{at.x,at.y,at.z+.45f},vise::Vec3{at.x,at.y,at.z-.08f},Rays::WAYS[rays.use[Rays::WALLS].way].flags,car,Rays::WAYS[rays.use[Rays::WALLS].way].option);id&&*id){int32_t hit=0;vise::game::AlignedVec3 p{},n{};vise::NativeHandle e{};
   auto st=ask_game<int32_t>("SHAPETEST::GET_SHAPE_TEST_RESULT",*id,&hit,&p,&n,&e,false);sure=st&&*st==2;if(sure&&hit&&e.valid()&&ask_game<bool>("ENTITY::IS_ENTITY_A_PED",e).value_or(false))return yes("seen by a ray");}
  Bones*b=nullptr;for(auto&x:lying)if(same_entity(x.e,q.e))b=&x;if(!b){if(lying.size()>24)lying.erase(lying.begin());lying.push_back({q.e});b=&lying.back();}
  if(t-b->t>.1){b->t=t;static const char*names[]={"SKEL_Head","SKEL_Spine3","SKEL_Pelvis","SKEL_L_Calf","SKEL_L_Foot","SKEL_R_Calf","SKEL_R_Foot"};for(int i=0;i<7;i++){if(b->no[i]==-2)b->no[i]=ask_game<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",q.e,jo(names[i])).value_or(-1);auto w=bone_where(q.e,b->no[i]);b->there[i]=w&&len(*w-q.p)<3;if(b->there[i])b->at[i]=*w;}}
  static const int pairs[][2]={{0,2},{0,1},{1,2},{2,3},{3,4},{2,5},{5,6}};bool any=false;for(auto&k:pairs)if(b->there[k[0]]&&b->there[k[1]]){any=true;const V a=b->at[k[0]],r=b->at[k[1]]-a;const float l=r.x*r.x+r.y*r.y,f=l>1e-6f?std::clamp(((at.x-a.x)*r.x+(at.y-a.y)*r.y)/l,0.f,1.f):0;const V c=a+r*f-at;if(c.x*c.x+c.y*c.y<.24f*.24f&&c.z>-.35f&&c.z<.45f)return yes("by its bones");}
  if(!any&&!sure&&d.x*d.x+d.y*d.y<.45f*.45f&&std::abs(d.z)<.6f)return yes("by its place");}
 return false;}
// ---------------------------------------------------------------- which tires skid
// Always measured, for every wheel of every vehicle, in one of two ways that do not depend on each other:
// 1. The game's own record of each wheel. Which number in it is the turning speed is found out by watching wheels roll (SpinFinder) and then kept in a file, so the next start knows it at once.
// 2. The bone of each wheel turns with it. How far it turned since the last frame gives the speed. Which of the game's functions reports it is found out by driving.
// The tread against the road is the skid. Only while neither has been found yet does a burnout count for the rear tires.
std::string id_text(Id i){char b[40];snprintf(b,sizeof b,"%016llX-%016llX",(unsigned long long)i.lo,(unsigned long long)i.hi);return b;}
float heat_known(Id id,int i); // from the engine, below
struct Tracked{Weight weight;Steering aim;float load[10]{1,1,1,1,1,1,1,1,1,1};bool near_=false,real_spin=true;int why[10]{};/* the weight on every tire, where the front wheels point, why a tire smokes */ bool touch[10]{true,true,true,true,true,true,true,true,true,true},all_down=true,landed=false,steady_told=false;double touch_at[10]{},high_at=0;bool rim[10]{};double rim_at[10]{};float off[10]{},puff[10]{},puffs[10]{},height=99,steady=0,sp_=0;/* which tires touch the road, how long each has been in the air, and the puff each gives at touchdown (s left) */Make make;bool made=false;Patch patch[10];float patch_r[10]{};bool tilts=false,told_size=false;float lean=0,tipping=0,middle=.5f,axle[10][5]{};uint8_t axles[10]{},tries=0;double size_at=0;/* how far it leans: sine of the angle, to the right above 0; how fast that changes, 1/s; height of its center over the road; heights of its axles as measured */uintptr_t rec[10]{};bool straight=false;V prevFacing;float yawRate=0,air=0;bool lu=false;int os[10];V ou[10];Wheel r[10];float water[10]{};GroundInfo la;double ground_=0,vu=0,tt=0,asked=0,smoked=-1e9;bool roofed=false,noDriver=false,engineOff=false,told=false;
 Vehicle last;Bounds g;bool have=false,hidden=false,active=false;double due=0,hide_at=0;float wait=0; // the last reading, when the next one is due and the game time since
 bool active_=false,low=false,high=false;double lights_at=0;int lb=-2,rb=-2;V lamp[2];bool works[2]{};}; // headlights: on, their bones, where they are on the car, which of them work
std::unordered_map<Id,Tracked,IdHash> tracked_all;SpinSource turning;WheelMemory records;SpinFinder finder;SizeFinder sizes;

// Everything on wheels near p, nearest first. Those already known are not asked for their place again.
void list_vehicles(V p,float radius_,bool everyone,double t){around.clear();auto set=ask_game<int32_t>("ITEMSETS::CREATE_ITEMSET",true);if(!set)return;ask_game<int32_t>("ENTITY::_GET_ENTITIES_NEAR_POINT",vise::Vec3{p.x,p.y,p.z},radius_,*set,2);std::vector<std::pair<float,Ent>> d;
 int n=std::min(ask_game<int32_t>("ITEMSETS::GET_ITEMSET_SIZE",*set).value_or(0),64);for(int i=0;i<n;i++){auto it=ask_game<int32_t>("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET",i,*set);if(!it)continue;auto e=ask_game<Ent>("MISC::_GET_VEHICLE_FROM_INDEXED_ITEM",*it);if(!e||!e->valid()||(!everyone&&ai&&same_entity(*e,ma)))continue;
  if(auto k=tracked_all.find(key_of(*e));k!=tracked_all.end()&&k->second.have&&t-k->second.vu<.2)d.push_back({len(k->second.last.center-p),*e});else if(auto q=ask_game<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",*e,true))d.push_back({len(vv(*q)-p),*e});}
 tell_game("ITEMSETS::DESTROY_ITEMSET",*set);std::sort(d.begin(),d.end(),[](auto&a,auto&b){return a.first<b.first;});for(auto&x:d)around.push_back(x.second);}
std::optional<V> bone_where(Ent e,int b){if(b<0)return std::nullopt;auto w=ask_game<vise::Vec3>("ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE",e,b);if(!w||!bon(vv(*w)))return std::nullopt;return vv(*w);}
std::filesystem::path place_file(){return folder_/L"Fluid Smoke Dynamics.wheels";}
void keep_place(){if(finder.found())later([p=finder.places[finder.best()],r=sizes.field]{std::ofstream f(place_file(),std::ios::trunc);f<<"1.0.2.1 "<<p.field<<" "<<p.sign[0]<<" "<<p.sign[1]<<"\n";if(r>=0)f<<"radius "<<r<<"\n";});}
void find_spin(){static bool first=true;if(first){static bool asked=false;if(!asked){asked=true;later([]{records.open();});}if(!records.ready())return;first=false;if(!records.open()){write_log("wheel records: this is not the game version they are known for, the bones are used");return;}std::string v;SpinFinder::Place p;if(std::ifstream f(place_file());f>>v>>p.field>>p.sign[0]>>p.sign[1]&&v=="1.0.2.1"&&p.field>=0&&p.field<SpinFinder::N&&std::abs(p.sign[0])==1&&std::abs(p.sign[1])==1){finder.use(p);write_log("wheel records: turning speed at 0x%X, known from last time",p.field*4);std::string w;int r=-1;if(f>>w>>r&&w=="radius"&&r>=0&&r<SpinFinder::N){sizes.use(r);write_log("wheel records: radius at 0x%X, known from last time",r*4);}}else write_log("wheel records can be read; looking for the turning speed");}}
// The turning speed of wheel i from the game's record, above 0 forward.
std::optional<float> spin_record(Tracked&z,int i,const Vehicle&v,V vel){const uintptr_t w=z.rec[i];if(!w)return std::nullopt;const float vl=dot(vel,v.forward);const bool rolls=z.straight&&std::abs(dot(vel,v.rightward))<.5f;const float size=z.r[i].hub>0?z.r[i].hub:z.r[i].radius; // the height goes before a size that was measured with this very number
 if(!finder.found()){if(!rolls||size<=0||!finder.wants(w,vl))return std::nullopt;static std::vector<float> all(SpinFinder::N);if(!records.record(w,all.data()))return std::nullopt;finder.look(w,i&1,vl,all.data(),size);if(!finder.found())return std::nullopt;
  const auto&p=finder.places[0];write_log("wheel spin is measured from the wheel records (0x%X, %d matching): every tire that really skids can smoke",p.field*4,(int)finder.places.size());keep_place();}
 float x[8];const int n=(int)finder.places.size();for(int k=0;k<n;k++){if(!records.number(w,finder.places[k].field,x[k])||std::abs(x[k])>2000)return std::nullopt;x[k]*=finder.places[k].sign[i&1];}
 if(n>1){const int was=finder.best();finder.compare(x,vl);if(finder.best()!=was){write_log("wheel records: 0x%X follows the wheel better",finder.places[finder.best()].field*4);keep_place();}}
 const float turn=x[finder.best()];if(rolls&&std::abs(vl)>4&&finder.check(turn,vl,size)){write_log("wheel records: the turning speed no longer matches, looking again");later([]{std::error_code e;std::filesystem::remove(place_file(),e);});return std::nullopt;}return turn;}
// Does the game only carry this vehicle along, without real wheels on the road? (carried_along in wheels.hpp). And a wheel that was never seen rolling may have a record that is not kept up: its 0 is no locked brake.
void carried(Tracked&z,bool burn){float x[10]{};bool k[10]{};if(finder.found())for(int i=0;i<10;i++)if(z.rec[i])k[i]=records.number(z.rec[i],finder.places[finder.best()].field,x[i]);
 for(int i=0;i<10;i++){const int j=i<2?i+2:i&1;z.r[i].carried=!burn&&k[i]&&k[j]&&carried_along(x[i],x[j],z.r[i].size(),z.r[j].size());z.r[i].untold=!z.r[i].rolled;}}
// What is remembered about a vehicle. After a break (it was out of sight, or far away) nothing measured before says how it moves now.
Tracked&known_vehicle(Id id,double t){auto&z=tracked_all[id];if(t-z.vu>.3){z.prevFacing={};z.yawRate=0;z.weight.forget();z.aim={};for(auto&w:z.r){w.had=w.rolled=false;w.lon=w.side=w.slip=w.rub=w.settled=w.held=w.idle=0;}z.have=z.active=z.tilts=false;z.wait=0;z.due=0;}z.vu=t;return z;}
void turning_rate(Tracked&z,V forward,float dt){if(dt>0&&len(z.prevFacing)>.5f)z.yawRate+=(std::clamp(cross(z.prevFacing,forward).z/dt,-5.f,5.f)-z.yawRate)*std::min(1.f,dt*15);if(dt>0||len(z.prevFacing)<.5f)z.prevFacing=forward;}
// ---- The size of every wheel. Nothing is taken for granted: a scooter has a third of the radius of a tractor.
// 1. The game's record may hold the radius. Which number that is, is only believed once it matched wheels of many different sizes (SizeFinder); from then on it is known at first sight.
// 2. Else it is measured while the wheel rolls (learn_size in wheels.hpp). 3. Until then the height of the axle over the road is a first idea of it.
void game_sizes(Tracked&z){if(sizes.found())for(int i=0;i<10;i++){Wheel&w=z.r[i];float x;if(z.rec[i]&&w.radius<=0&&records.number(z.rec[i],sizes.field,x)&&SpinFinder::fits(x,w.hub))w.radius=x,w.from=3;}}
// A size was proven by driving: does the record hold it as well, and is that still the right number?
void proven_size(Tracked&z,int i){const uintptr_t w=z.rec[i];const float m=z.r[i].guess;if(!w)return;
 if(sizes.found()){float x;if(records.number(w,sizes.field,x)&&sizes.check(x,m)){write_log("wheel records: the radius no longer matches, it is measured again");for(auto&c:tracked_all)for(auto&q:c.second.r)if(q.from==3)q.radius=0,q.from=0;keep_place();}return;}
 static std::vector<float> all(SpinFinder::N);if(sizes.searching()&&records.record(w,all.data())&&sizes.look(m,all.data())){write_log("wheel records: the radius of a wheel is at 0x%X, it fits wheels of many sizes",sizes.field*4);keep_place();}}
// How far from its middle a vehicle can have a wheel. A large plane is not a car.
float reach_of(const Bounds&g){return std::max(14.f,.6f*std::max(g.hi.y-g.lo.y,g.hi.x-g.lo.x)+3);}
// ---- Every tire on its own: does it touch the ground? The game only tells whether all wheels do. While they do, that settles it. Else (a wheelie, a leaning bike, a car over a crest, a plane coming down)
// the ground under each tire is looked up, some 12 times a second. Up to 4.0 one wheel in the air switched off the smoke of all the others.
bool touches(Tracked&z,int i,V foot,float dt,double t,double every=.08){if(z.all_down){z.touch[i]=true;z.touch_at[i]=0;}
 else if(t>=z.touch_at[i]){z.touch_at[i]=t+every;const GroundInfo q=ground_under(foot+V{0,0,.9f});z.touch[i]=q.sure?foot.z-q.z<(z.r[i].radius>0?.10f:.18f):z.air<=.15f;}
 if(z.touch[i])z.off[i]=0;else z.off[i]+=dt;return z.touch[i];}
// Planes: a tire that comes down stands still and the runway tears it up to speed. For a moment it slides with all of the plane's speed: the puff at touchdown.
// Looked up only near the ground, and nothing happens in the air or while taxiing. Tires need no heat for it: it is the skin of the tread that burns.
constexpr float PUFF=.35f;
bool near_ground(Tracked&z,V middle,float speed,double t){if(t>=z.high_at){z.high_at=t+(z.height<40?.05:.3);const GroundInfo q=ground_under(middle);z.height=q.sure?middle.z-q.z:99;}return speed>12&&z.height<14;}
float touchdown(Tracked&z,int i,float was_off,float speed,float dt){float&p=z.puff[i];if(z.touch[i]&&was_off>.6f&&speed>15){p=PUFF;static int left=20;if(left>0){left--;write_log("touchdown: tire %d of a plane meets the runway at %.0f km/h",i,speed*3.6f);}}
 const float r=std::clamp(p/PUFF,0.f,1.f);p=z.touch[i]?std::max(0.f,p-dt):0;return r*std::clamp((speed-10)/25,0.f,1.f);}
// A tire that has come off the rim gives no rubber smoke. The game counts tires as lf, rf, lm1, rm1, lr, rr (VISE reference, vehicle-physics-controls-1.0.2.1.md); it has no number for further ones.
bool bare_rim(Ent e,Tracked&z,int i,double t){static const int NO[]={0,1,4,5,2,3};if(i>5)return false;if(t>=z.rim_at[i]){z.rim_at[i]=t+.5;z.rim[i]=ask_game<bool>("VEHICLE::IS_VEHICLE_TYRE_BURST",e,(int32_t)NO[i],true).value_or(false);}return z.rim[i];}
// All rules that can keep one tire from smoking, and the puff of a landing plane. foot: where it stands on the road. Returns whether it touches the ground.
bool tire_rules(Ent e,Tracked&z,int i,V foot,const Bounds&g,float speed,Slip&q,float dt,double t){const float was=z.off[i];const bool down=touches(z,i,foot,dt,t);
 z.puffs[i]=0;if(g.make.plane){const float puff=z.puffs[i]=touchdown(z,i,was,speed,dt);if(puff>q.amount){q.why=LANDS;q.amount=puff;q.speed=std::max(q.speed,speed*puff);q.way=0;}}
 if(!down||(q.amount>0&&bare_rim(e,z,i,t)))q.none(),z.puffs[i]=0;return down;}
// Height of an axle over the road. One wheel at a time, a few looks each, and none once the size is known.
void axle_heights(Ent e,Tracked&z,const Vehicle&v,const Bounds&g,double t){if(t<z.size_at||z.tries>40)return;int i=-1;for(int k=0;k<10;k++)if(z.os[k]>=0&&z.r[k].radius<=0&&z.axles[k]<5&&(i<0||z.axles[k]<z.axles[i]))i=k;if(i<0)return;
 z.tries++;z.size_at=t+.3;Wheel&w=z.r[i];auto p=bone_where(e,z.os[i]);if(!p||len(*p-v.center)>reach_of(g)||!ask_game<bool>("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS",e).value_or(true))return;
 const GroundInfo q=ground_under(*p+V{0,0,.6f});if(!q.sure&&!ground_failed)return;const float r=(p->z-(q.sure?q.z:v.center.z-(g.hi.z-g.lo.z)*.5f))/axle_share(w.upright);if(!(r>.06f&&r<1.6f))return;
 float*a=z.axle[i];a[z.axles[i]++]=r;std::sort(a,a+z.axles[i]);w.hub=a[(z.axles[i]-1)/2];if(z.axles[i]==1)z.size_at=0;share_size(z.r,10);} // the first look at every wheel at once, more of them later
// Something on two wheels leans. The game gives the place of a point above it, as the bike sees it, in the world.
void leaning(Ent e,Tracked&z,const Vehicle&v,const Bounds&g,float dt){if(!g.leans)return;const char*n="ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS";auto a=ask_game<vise::Vec3>(n,e,vise::Vec3{0,0,1}),b=ask_game<vise::Vec3>(n,e,vise::Vec3{0,0,0});if(!a||!b)return;
 const V u=vv(*a)-vv(*b);if(!bon(u)||std::abs(len(u)-1)>.05f)return;const float l=std::clamp(dot(u,v.rightward),-.95f,.95f);if(dt>0&&z.tilts)z.tipping+=(std::clamp((l-z.lean)/dt,-6.f,6.f)-z.tipping)*(1-std::exp(-dt/.05f));else z.tipping=0;
 z.lean=l;z.tilts=true;const float up=std::sqrt(1-l*l);for(auto&w:z.r)w.upright=up;static bool said=false;if(std::abs(l)>.25f&&!said){said=true;write_log("a leaning bike is measured: %.0f degrees",std::asin(l)*57.3f);}}
// Where wheel i stands on the road, from the place of its axle. known: false for a made-up place.
V stands(const Tracked&z,int i,V axle,V rightward){const Wheel&w=z.r[i];const float r=w.size();axle.z-=r*axle_share(w.upright);return z.lean==0?axle:axle+rightward*(r*beside_axle(z.lean));}
// For the write_log, once per model: the sizes of its wheels and how they are known.
void tell_sizes(Ent e,Tracked&z,const Bounds&g){if(z.told_size)return;bool any=false;for(int i=0;i<10;i++)if(z.os[i]>=0){if(z.r[i].radius<=0)return;any=true;}if(!any)return;z.told_size=true;static std::unordered_map<uint64_t,bool> seen;if(seen.size()>=80||!seen.emplace(ask_game<uint64_t>("ENTITY::GET_ENTITY_MODEL",e).value_or(0),true).second)return;
 std::string l;for(int i=0;i<10;i++)if(z.os[i]>=0){static const char*how[]={"?","rolling","like its neighbor","the game's own number"};char b[70];snprintf(b,sizeof b,"%s%d: %.2f m (%s)",l.empty()?"":", ",i,z.r[i].radius,how[std::clamp(z.r[i].from,0,3)]);l+=b;}const Patch&p=z.patch[2];write_log("wheel sizes of a %s (class %d), %.1f x %.1f m, weight %.0f: %s; rear tires estimated from kind, size and weight: %.2f wide, %.2f long, %.2f of the smoke of a car tire",g.make.bicycle?"bicycle":g.make.bike?"bike":g.make.quad?"quad":g.make.plane?"plane":g.make.heli?"helicopter":heavy(z.make)?"truck":"vehicle",z.make.kind,g.hi.x-g.lo.x,g.hi.y-g.lo.y,z.make.weight,l.c_str(),p.wide,p.length,p.load);}
// What kind of vehicle it is and how much of each of its tires rubs the road (tire_patch in wheels.hpp). Worked out once, and again when the size of a wheel has become known.
void tire_sizes(Ent e,Tracked&z,const Bounds&g){if(!z.made){z.made=true;z.make=g.make;z.make.kind=ask_game<int32_t>("VEHICLE::GET_VEHICLE_CLASS",e).value_or(-1);const float w=ask_game<float>("ENTITY::_GET_ENTITY_MASS",e).value_or(0.f);z.make.weight=w>20&&w<300000?w:0;z.make.wheels=int(std::count_if(z.os,z.os+10,[](int b){return b>=0;}));for(auto&r:z.patch_r)r=-1;}
 for(int i=0;i<10;i++){const float r=z.r[i].radius>0?z.r[i].radius:z.r[i].hub;if(std::abs(r-z.patch_r[i])>.004f)z.patch_r[i]=r,z.patch[i]=tire_patch(z.make,r,i);}}
Tracked&track_wheels(Ent e,const Vehicle&v,const Bounds&g,double t){auto&z=known_vehicle(key_of(e),t);find_spin();{const int n=records.wheels(e,z.rec);static bool said=false;if(n&&!said){said=true;write_log("wheel records: %d wheels on the first vehicle",n);}}if(!z.lu){z.lu=true;const char*n[]={"wheel_lf","wheel_rf","wheel_lr","wheel_rr","wheel_lm1","wheel_rm1","wheel_lm2","wheel_rm2","wheel_lm3","wheel_rm3"};
  for(int i=0;i<10;i++){z.os[i]=ask_game<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",e,jo(n[i])).value_or(-1);if(auto q=bone_where(e,z.os[i]);q&&len(*q-v.center)<reach_of(g)){V d=*q-v.center;z.ou[i]={dot(d,v.rightward),dot(d,v.forward),d.z};}else z.os[i]=-1;}}
 game_sizes(z);return z;}
// The bones that tell where the wheels point, asked in the way that was found to work.
std::optional<V> bone_angles(Ent e,int bone){static const struct{const char*n;bool b;}F[]={{"ENTITY::_GET_WORLD_ROTATION_OF_ENTITY_BONE",false},{"ENTITY::_GET_WORLD_ROTATION_OF_ENTITY_BONE",true},{"ENTITY::_GET_LAST_DRAWN_ROTATION_OF_ENTITY_BONE",false},{"ENTITY::_GET_LAST_DRAWN_ROTATION_OF_ENTITY_BONE",true}};
 if(bone<0)return std::nullopt;const auto&f=F[turning.which%4];auto w=ask_game<vise::Vec3>(f.n,e,bone,f.b,(int32_t)2);if(!w||!bon(vv(*w)))return std::nullopt;return vv(*w);}
// The weight on every tire now, and where the front wheels point. near_: the own car and those around it. Further away nobody sees whether a front wheel is dragged a little, so it is not asked.
void forces(Ent e,Tracked&z,const Vehicle&v,const Bounds&g,bool near_,float dt){V at[10];bool there[10];for(int i=0;i<10;i++)at[i]=z.ou[i],there[i]=z.os[i]>=0;if(z.weight.sy==0)z.weight.place(at,there,10,g.hi.z-g.lo.z);z.weight.step(v.velocity,dt);for(int i=0;i<10;i++)z.load[i]=there[i]?z.weight.on(at[i],v.rightward,v.forward,g.leans):1;
 z.near_=near_;const bool asks=turning.good&&turning.tried<16;for(int i=0;i<2;i++)z.r[i].aimed=asks;if(!asks)return;
 if(near_&&len(v.velocity)>2.5f){static unsigned turn=0;const int k=2+(turn++&1),back=z.os[k]>=0?k:2;const auto l=bone_angles(e,z.os[0]),r=bone_angles(e,z.os[1]),b=bone_angles(e,z.os[back]);z.aim.look(l?&*l:nullptr,r?&*r:nullptr,b?&*b:nullptr,turning.unit(),v.rightward,z.yawRate,std::max(std::abs(z.r[0].turn),std::abs(z.r[1].turn)),dt);}
 else{z.aim.trust=std::max(0.f,z.aim.trust-4*dt);z.aim.had=false;z.aim.settled=0;}
 const float sure=z.aim.believed(len(z.weight.a));for(int i=0;i<2;i++)z.r[i].steer=z.aim.angle[i],z.r[i].trust=sure;}
Slip wheelspin(Ent e,Tracked&z,int i,const Vehicle&v,V ou,bool burn,float g,float dt){static const struct{const char*n;bool b;}F[]={{"ENTITY::_GET_WORLD_ROTATION_OF_ENTITY_BONE",false},{"ENTITY::_GET_WORLD_ROTATION_OF_ENTITY_BONE",true},{"ENTITY::_GET_LAST_DRAWN_ROTATION_OF_ENTITY_BONE",false},{"ENTITY::_GET_LAST_DRAWN_ROTATION_OF_ENTITY_BONE",true}};
 V vel=v.velocity+cross(V{0,0,z.yawRate},ou-v.center);if(z.lean!=0)vel=vel-v.rightward*(z.tipping*z.middle); /* a bike that tips over to one side moves its middle that way, not the tires */ z.r[i].up=!z.all_down;z.r[i].free=z.tilts&&i<2;z.straight=std::abs(z.yawRate)<.15f&&!burn&&z.all_down;/* a wheel that turns in the air says nothing about its size */const auto turn=spin_record(z,i,v,vel);
 // With the turning speed from the record the bone only tells where a front wheel points, and that matters once it could slide sideways.
 V a{};bool lu=false;if(turning.tried<16&&z.os[i]>=0&&(!turn||!turning.good))if(auto w=ask_game<vise::Vec3>(F[turning.which%4].n,e,z.os[i],F[turning.which%4].b,(int32_t)2)){a=vv(*w);lu=bon(a);}
 const bool forward=turning.good,judged=z.r[i].judged;const int tries=turning.tried,from=z.r[i].from;
 Slip r=wheel_slip(z.r[i],turning,lu?&a:nullptr,v.rightward,v.forward,vel,i<2,burn,g,dt,turn?&*turn:nullptr);if(!from&&z.r[i].from)share_size(z.r,10);if(!judged&&z.r[i].judged)proven_size(z,i);
 if(!forward&&turning.good)write_log("wheel spin is measured from the bones (way %d)",turning.which%8);if(tries<16&&turning.tried>=16)write_log("the bones of the wheels do not turn");
 if(z.r[i].free&&r.amount>.05f){static double next=0;static int left=40;const double t=seconds_now();if(left>0&&t>next){next=t+1;left--;const Wheel&w=z.r[i];write_log("front tire of a bike slides: %.0f km/h, leans %.0f degrees, turning %.2f rad/s, sideways %.1f m/s for %.2f s, turns %.1f rad/s, tread %+.1f m/s, heat %.0f, skid %.2f, measured by %s",len(v.velocity)*3.6f,std::asin(z.lean)*57.3f,z.yawRate,w.side,w.slid,-w.turn,w.lon,heat_known(v.id,i),r.amount,turn?"record":turning.good&&lu?"bone":"nothing yet");}}
 {static double next=0;static int left=40;const double t=seconds_now();if(left>0&&r.amount>.5f&&t>next){next=t+2;left--;write_log("skid: wheel %d of a vehicle at %.1f m/s, tread %.1f m/s over the road, measured by %s",i,len(v.velocity),r.speed,turn?"record":turning.good&&lu?"bone":"nothing yet");}}
 return r;}
void check_roof(Tracked&z,V p,const GroundInfo&road_,double t,bool finder){if(!finder){z.roofed=false;return;}if(t<z.tt||!road_.sure)return;z.tt=t+.25;z.roofed=under_cover(p,road_);static bool said=false;if(z.roofed&&!said){said=true;write_log("under a roof or bridge: the road counts as dry");}}
// The game keeps vehicles around that it does not show. They neither smoke nor stand in the smoke.
bool hidden_vehicle(Ent e){const bool h=!ask_game<bool>("ENTITY::IS_ENTITY_VISIBLE",e).value_or(true)||ask_game<int32_t>("ENTITY::GET_ENTITY_ALPHA",e).value_or(255)==0;static bool said=false;if(h&&!said){said=true;write_log("a hidden vehicle is left out");}return h;}
// ---- The same rules for every tire: those of the own car, of other cars, and the further wheels of trucks.
Slip tire_skid(Ent e,Tracked&z,int i,const Vehicle&v,V p,bool burn,float gas,float dt){Slip q=wheelspin(e,z,i,v,p,burn,gas,dt);if(!wheel_believed(z.r[i],len(v.velocity),burn,dt)){static int left=20;if(q.amount>0&&left>0&&!z.told){left--;z.told=true;write_log("not believed: wheel %d of %s at %.1f km/h turns at %.1f rad/s, which is stuck or jumps",i,id_text(key_of(e)).c_str(),len(v.velocity)*3.6f,-z.r[i].turn);}q={};}return q;}
// A vehicle that stands needs somebody at the wheel and a running engine to spin its tires. Only asked while they seem to spin. True: they do not.
bool nobody_spins(Ent e,Tracked&z,float speed,double t){if(speed>=1.5f)return false;if(t>=z.asked){z.asked=t+.25;auto who=ask_game<Ent>("VEHICLE::GET_DRIVER_OF_VEHICLE",e);z.noDriver=who&&!who->valid();z.engineOff=!ask_game<bool>("VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING",e).value_or(true);}
 static bool said=false;if((z.noDriver||z.engineOff)&&!said){said=true;write_log("a parked vehicle %s does not smoke",z.noDriver?"without a driver":"with its engine off");}return z.noDriver||z.engineOff;}
// For the write_log: every vehicle that starts to smoke while it stands.
void standing_smoke(Ent e,Tracked&z,const Vehicle&v,float most,bool burn,bool mine,double t){if(most<=.02f||len(v.velocity)>=1.5f)return;const bool fresh=t-z.smoked>2;z.smoked=t;static int left=400;if(!fresh||left<=0)return;left--;const auto who=ask_game<Ent>("VEHICLE::GET_DRIVER_OF_VEHICLE",e);
 write_log("smokes while standing: %s %s, %.1f km/h, wheels lf %.1f rf %.1f lr %.1f rr %.1f rad/s, turning %.2f rad/s, burnout %s, driver %s, engine %s",mine?"own car":"car",id_text(key_of(e)).c_str(),len(v.velocity)*3.6f,-z.r[0].turn,-z.r[1].turn,-z.r[2].turn,-z.r[3].turn,z.yawRate,burn?"yes":"no",!who?"unknown":who->valid()?id_text(key_of(*who)).c_str():"none",ask_game<bool>("VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING",e).value_or(true)?"on":"off");}
// Made-up wheels are only for something that must have some. A helicopter on skids or a plane whose wheels are not known by name has none.
bool no_tires(const Bounds&g,const Tracked&z){return (g.make.heli||g.make.plane)&&std::all_of(z.os,z.os+10,[](int b){return b<0;});}
// For the write_log: a tire that smokes while the vehicle goes straight on at a steady speed. That should not happen, so it says why.
const char*const WHY[WHYS]={"grips","spins","brakes or locks","slides sideways","scuffs","lands","the game says burnout"};
void steady_smoke(Ent e,Tracked&z,const Vehicle&v,const Slip*did,float most,float dt){const float sp=len(v.velocity);const bool calm=sp>4&&std::abs(z.yawRate)<.05f&&dt>0&&std::abs(sp-z.sp_)<1.f*dt+.02f;z.sp_=sp;z.steady=calm&&most>.05f?z.steady+dt:0;if(z.steady<1.5f||z.steady_told)return;z.steady_told=true;static int left=40;if(left--<=0)return;
 int i=0;for(int k=1;k<10;k++)if(did[k].amount>did[i].amount)i=k; /* the one that skids most, not the one whose tread is fastest */ const Wheel&w=z.r[i];write_log("smokes while driving steadily: %s, %.0f km/h, wheel %d: radius %.2f (%s), turns %.1f rad/s, tread %+.1f m/s, sideways over the road %.1f m/s, steered %.0f degrees (believed %.2f), skid %.2f because it %s",id_text(key_of(e)).c_str(),sp*3.6f,i,w.size(),w.from==3?"the game's":w.from?"measured":"not known",-w.turn,w.lon,w.side,i<2?w.steer*57.3f:0.f,i<2&&w.aimed?w.trust:1.f,most,WHY[did[i].why]);}
// The tires of another vehicle.
void tires(Ent e,Vehicle&v,const Bounds&g,const Weather&w,const Options&o,float away,float dt,double t){In part(THEIR_TIRES);if(!g.wheels)return;v.id=key_of(e);auto&z=track_wheels(e,v,g,t);if(no_tires(g,z))return;
 const float speed_=len(v.velocity),bas=v.center.z-(g.hi.z-g.lo.z)*.5f;const bool burn=speed_<25&&ask_game<bool>("VEHICLE::IS_VEHICLE_IN_BURNOUT",e).value_or(false),rolls=speed_>2.5f&&(o.driveDust>0||o.dust[SNOW].amount>0);
 const bool without=std::all_of(z.os,z.os+10,[](int b){return b<0;});float dm=0,far_off=0;bool scuffs=false;leaning(e,z,v,g,dt);axle_heights(e,z,v,g,t);tire_sizes(e,z,g);v.thin=g.leans;carried(z,burn);
 const bool flies=g.make.plane&&near_ground(z,v.center,speed_,t);if(flies||rolls||burn||z.active_||(!g.make.plane&&speed_>2.5f))z.all_down=ask_game<bool>("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS",e).value_or(true);else if(g.make.plane)z.all_down=speed_<12;z.air=z.all_down?0:z.air+dt;forces(e,z,v,g,away<(z.near_?40.f:35.f),dt);Slip did[10];
 for(int i=0;i<10;i++){if(without?i!=2&&i!=3:z.os[i]<0)continue;Tire p;p.nr=i;p.patch=z.patch[i];const V l=without?V{(i&1?1.f:-1.f)*(v.halfWidth-.08f),-(g.hi.y-g.lo.y)*.31f,0}:z.ou[i];p.p=v.center+v.rightward*l.x+v.forward*l.y+V{0,0,l.z};if(!without)z.middle=v.center.z-stands(z,i,p.p,v.rightward).z;
  Slip q=tire_skid(e,z,i,v,p.p,burn,.75f,dt);if(z.la.g<=WOOD&&spins_for_nothing(z.r[i],q,speed_,z.yawRate,dot(z.weight.a,v.forward),burn,dt)){static int left=20;if(z.real_spin&&left>0){left--;write_log("not believed: wheel %d of %s seems to spin at %.0f km/h without pushing: turns %.1f rad/s, radius %.2f, front %.1f rear %.1f rad/s",i,id_text(key_of(e)).c_str(),speed_*3.6f,-z.r[i].turn,z.r[i].size(),-z.r[0].turn,-z.r[2].turn);}z.real_spin=false;q.none();}if(!without){V at=p.p;if(!z.all_down)if(auto x=bone_where(e,z.os[i]);x&&len(*x-v.center)<reach_of(g))at=*x;tire_rules(e,z,i,stands(z,i,at,v.rightward),g,speed_,q,dt,t);p.puff=z.puffs[i];}
  {static double next=0;static int left=60;const V at=v.velocity+cross(V{0,0,z.yawRate},p.p-v.center);const float side=std::abs(dot(at,v.rightward)),sp=len(v.velocity);const bool turns=sp>10&&std::abs(z.yawRate)*sp>5; // a hard turn (over half a g), or a skid
   if(left>0&&(turns||q.amount>.02f)&&i>1&&t>next){next=t+1;left--;const Wheel&k=z.r[i];write_log("other vehicle %s, wheel %d: %.0f km/h, turning %.2f rad/s, sideways %.1f m/s (%.0f deg), tread %+.1f m/s, radius %.2f (%s), measured by %s, heat %.0f, skid %.2f",id_text(v.id).c_str(),i,sp*3.6f,z.yawRate,side,std::atan2(side,std::max(.1f,std::abs(dot(at,v.forward))))*57.3f,k.lon,k.size(),k.from==3?"the game's":k.from?"measured":k.hub>0?"height of the axle":"not known",z.rec[i]&&finder.found()?"record":turning.good?"bone":"nothing",heat_known(v.id,i),q.amount);}}did[i]=q;z.why[i]=q.why;p.load=z.load[i];p.slide_=q.amount;p.spin=q.speed;p.scuff=q.scuff;p.rub=q.rub;p.sens=q.way;dm=std::max(dm,q.amount);scuffs|=o.tireHeat&&q.scuff>0;if(std::abs(z.r[i].turn)>1&&z.r[i].held<=.3f)far_off=std::max(far_off,std::abs(z.r[i].lon));v.tires.push_back(p);}
 z.active=dm>0||scuffs||burn||far_off>1.5f+.1f*speed_||(!finder.found()&&speed_>.3f); // skids, or might be about to: read in every frame
 if(dm>0&&nobody_spins(e,z,speed_,t)){dm=0;for(auto&p:v.tires)p.slide_=p.scuff=0;}
 if(dm>0&&without&&z.air>.15f){dm=0;for(auto&p:v.tires)p.slide_=p.scuff=0;}z.active_=z.active||flies;z.active=z.active_;steady_smoke(e,z,v,did,dm,dt);standing_smoke(e,z,v,dm,burn,false,t);
 if((dm>0||scuffs||rolls)&&t>=z.ground_){z.ground_=t+.2;V m{};float n=0;for(auto&p:v.tires){const float k=.01f+p.slide_;m=m+p.p*k;n+=k;}if(n>0){GroundInfo x=ground_under(m*(1/n)+V{0,0,.6f});if(x.sure){z.la=x;if(w.wetness>.02f||w.snowing>.02f)check_roof(z,m*(1/n)-V{0,0,.22f},x,t,o.finder);else z.roofed=false;}}}
 const float mo=z.la.puddle?1.f:z.roofed?0.f:w.wetness,ne=z.roofed?0.f:w.snowing;const Ground on=covered(z.la.g,ne);for(auto&p:v.tires){float&water=z.water[p.nr];water=tire_wet(water,mo,speed_,p.slide_>0?p.spin:0,dt);const bool gives=p.slide_>0||(rolls&&(on>WOOD||o.roadDust>0));if(gives&&!without)if(auto q=bone_where(e,z.os[p.nr]);q&&len(*q-v.center)<reach_of(g))p.p=*q;
  if(without)p.p.z=bas;else p.p=stands(z,p.nr,p.p,v.rightward);p.p.z+=.22f;p.part=ground_share(z.la.g,std::max(mo,water),ne,o);p.dustShare=ground_dust(on,mo,ne);p.ground_=on;
  p.rollDust=rolls&&(without?z.air<=.15f:z.touch[p.nr])?drive_dust(on,mo,ne,speed_,p.slide_,o.roadDust)*(on==SNOW?1.f:wet_stop(on,mo,o))*(p.nr<2&&!o.allTiresDust?.35f:1.f):0;p.wet=std::max(mo,water);if(z.la.g<=WOOD)p.spin*=1+.25f*std::max(mo,ne);p.body=(p.slide_>0||p.scuff>0||p.rollDust>0)&&on_body(e,p.p-V{0,0,.22f},t);}
 tell_sizes(e,z,g);if(dm>.3f){static bool said=false;if(!said){said=true;write_log("another vehicle's tires smoke");}}}
// For the write_log: the IDs of the vehicles near, both halves, and how many have the first half in common.
void tell_ids(const Scene&s){static std::unordered_map<Id,bool,IdHash> seen;static int left=120,shared=-1;std::unordered_map<uint64_t,int> first;for(auto&e:around)first[e.lo]++;if(ai)first[ma.lo]++;int n=0;for(auto&x:first)if(x.second>1)n+=x.second;
 if(n!=shared&&left>0){shared=n;left--;write_log("IDs of the %d vehicles near: %d have the first half in common with another one",int(around.size())+(ai?1:0),n);}for(auto&e:around)if(left>0&&seen.size()<4000&&seen.emplace(key_of(e),true).second){left--;write_log("vehicle near: %s",id_text(key_of(e)).c_str());}}
// Which of the own headlights are on and whole, and where they are.
void car_lights(Ent e,Tracked&z,const Vehicle&v){In part(LAMPS);z.low=ask_game<bool>("VEHICLE::_GET_LIGHTS_STATE",e,0xC6A2C4F2u).value_or(false);z.high=ask_game<bool>("VEHICLE::_GET_LIGHTS_STATE",e,0xE3A0BAC9u).value_or(false);if(!z.low&&!z.high)return;
 if(z.lb==-2){z.lb=ask_game<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",e,jo("headlight_l")).value_or(-1);z.rb=ask_game<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",e,jo("headlight_r")).value_or(-1);}
 z.works[0]=z.lb>=0&&!ask_game<bool>("VEHICLE::GET_IS_LEFT_VEHICLE_HEADLIGHT_DAMAGED",e).value_or(false);z.works[1]=z.rb>=0&&!ask_game<bool>("VEHICLE::GET_IS_RIGHT_VEHICLE_HEADLIGHT_DAMAGED",e).value_or(false);
 for(int k=0;k<2;k++)if(z.works[k]){auto p=bone_where(e,k?z.rb:z.lb);if(!p||len(*p)<1||len(*p-v.center)>12){z.works[k]=false;continue;}const V d=*p-v.center;const float y=dot(d,v.forward);z.lamp[k]={dot(d,v.rightward),y,d.z-v.rise*y};}}
// Everything on wheels around the player.
// The own car and cars that skid are read in every frame. The others are read in turn: a moving one some 16 times a second, a far one 10, a parked one 5; in between it goes on the way it went.
void look_at(Ent e,Tracked&z,const Weather&w,const Options&o,V here,double t,bool smoking){In part(OTHER_CARS);const float dt=z.wait,j=.85f+.3f*float(IdHash{}(key_of(e))%97)/97;z.wait=0;z.active=false;z.due=t+.2*j;
 if(t>=z.hide_at){z.hide_at=t+.25*j;z.hidden=hidden_vehicle(e);}Vehicle v;if(z.hidden||!measure(e,v,z.g,z.have)){z.have=false;return;}turning_rate(z,v.forward,dt);v.yaw=z.yawRate;if(smoking)tires(e,v,z.g,w,o,len(v.center-here),dt,t);
 const float sp=len(v.velocity);if(sp>.3f)z.due=t+(len(v.center-here)>45?.1:.06)*j;z.last=std::move(v);z.have=true;}
void surroundings(Scene&s,const Options&o,float dt,double t,bool everyone){In part(OTHER_CARS);const bool smoking=o.otherCars>=.5f;const int n=smoking?20:10;static bool forward=false;if(forward!=everyone){forward=everyone;t_list=0;}
 if(my_turn(t_list,.4,t)){In p2(NEAR_LIST);list_vehicles(s.own_car.center,smoking?72.f:55.f,everyone,t);for(auto i=tracked_all.begin();i!=tracked_all.end();)if(t-i->second.vu>5)i=tracked_all.erase(i);else ++i;if(smoking)tell_ids(s);}
 s.others.clear();const Weather w=read_weather(t);int looks=0,fresh=0;for(auto&e:around){if((int)s.others.size()>=n)break;auto&z=known_vehicle(key_of(e),t);z.wait+=dt;bool now=z.active;
  if(!now&&t>=z.due){if(!z.have)now=fresh++<2;else if(looks<(slow_done?2:7)&&(script.used()<1.8||t>z.due+.25)){looks++;now=true;}}
  if(now)look_at(e,z,w,o,s.own_car.center,t,smoking);
  else if(z.have){Vehicle&v=z.last;const V d=v.velocity*dt;v.center=v.center+d;for(auto&p:v.tires)p.p=p.p+d;const float a=v.yaw*dt;V f{v.forward.x-v.forward.y*a,v.forward.y+v.forward.x*a,0};f=f*(1/len(f));v.forward=f;v.rightward={f.y,-f.x,0};}
  if(z.have&&!z.hidden)s.others.push_back(z.last);}}
// The own headlights, if they shine. With only one whole, both places are its own. The list of the game's lights is recognized by them; what light they give stands in that list.
void own_headlights(Scene&s){s.heads={};if(!ai)return;const auto i=tracked_all.find(key_of(ma));if(i==tracked_all.end()||s.own_car.id!=i->first)return;const Tracked&z=i->second;const Vehicle&v=s.own_car;if((!z.low&&!z.high)||(!z.works[0]&&!z.works[1]))return;
 V f=v.forward+V{0,0,v.rise};f=f*(1/len(f));for(int k=0;k<2;k++){const V q=z.lamp[z.works[k]?k:1-k];s.heads.pos[k]=v.center+v.rightward*q.x+v.forward*q.y+V{0,0,q.z+v.rise*q.y}+f*.06f;}s.heads.lit=true;}
// The search for walls, roofs and ceilings as after a start of the game: nothing found, nothing asked, no way of asking preferred. Once after every time it was switched off.
uint32_t finder_seen=0;
void finder_state(const Options&o){auto&seen=finder_seen;static bool clean=true;const uint32_t no=finder_no;if(o.finder&&seen==no){clean=false;return;}
 if(!clean||seen!=no){wall_watch=std::make_unique<WallWatch>();roof_watch={};building=std::move(*std::make_unique<AirMap>());rays=Rays{};found_walls=0;for(auto&z:tracked_all)z.second.roofed=false,z.second.tt=0;open_air(latest);if(!clean)write_log(o.finder?"walls and ceilings are looked for again, from nothing":"walls and ceilings are no longer looked for: open air everywhere");}
 seen=no;clean=!o.finder;}
// How much time passes in the game while real seconds pass on the clock: as much, less in slow motion, none in a pause. The game gives the length of its frame twice, as its world lives it
// and as it really was. Its own clock, which counts thousandths of a second and stands still in a pause, has the last word.
float rate_now=1;int passed_ms=0;
float game_time(float real){static int last=0;static double still=0,win_dt=0,win_ms=0,win=0,seen_ms=0,seen=0;static int wrong=0;static bool by_clock=false,said=false,runs=false;const auto f=ask_game<float>("MISC::GET_FRAME_TIME"),u=ask_game<float>("MISC::GET_SYSTEM_TIME_STEP");const auto c=ask_game<int32_t>("MISC::GET_GAME_TIMER");
 float x=1;const bool known=f&&u&&*f>=0&&*f<1&&*u>1e-4f&&*u<1;if(known)x=std::clamp(*f / *u,0.f,4.f);static double usual=1/60.;int step=0;if(c){step=*c-last;last=*c;passed_ms=step;if(step<0||step>1000)step=0;runs|=step>0;}
 seen+=real;seen_ms+=step;if(seen>.25){seen*=.5;seen_ms*=.5;}if(by_clock||!known)x=c&&runs&&seen>0?std::clamp(float(seen_ms/1000/seen),0.f,4.f):1.f;
 if(c&&runs){ // it has missed several of its usual steps, and at this speed it should have moved: a pause
  still+=real;if(step){if(still<.25)usual+=(std::min(still,.1)-usual)*.2;still=0;}else if(still>std::max(.03,3.5*usual)&&still*x>.006){x=0;if(seen>real)seen-=real;}}
 win+=real;win_dt+=real*x;win_ms+=step;if(win>2){if(c&&runs&&known&&!by_clock){wrong=std::abs(win_ms/1000-win_dt)>.25*std::max(win_dt,.2)?wrong+1:std::max(0,wrong-1);if(wrong>=4){by_clock=true;write_log("the length of a frame does not match the game's clock: the clock is used");}}win=win_dt=win_ms=0;}
 if(!said&&x<.8f){said=true;write_log("the game runs at %.0f%% of its speed: the smoke follows",x*100);}rate_now=x;return real*x;}
void tire_log(const Scene&s,const Options&o,float dt,double t); // below
// Every 10 seconds in which the own car skids: how its wheels were read, and how many pictures had no smoke and why. For finding out why smoke flickers.
enum Miss{IMAGES,CAMERA,PLACE,STARTING,SIZES,MISSES};std::atomic<int> missed[MISSES]{},pictures{0},smoky{0};std::atomic<bool> smoking{false}; // counted on the image side while the tires smoke
struct TenSeconds{struct W{int n=0,back=0,no[4]{},from[3]{},changes=0,last=-1;float lo=1e9f,hi=0,sum=0,least=1e9f,most=0,all=0,cold=1e9f,hot=0;double down=-9;bool was=false;}w[10];double begin=0;int ticks=0,flags=0;float shortest=9,longest=0,skid=0;bool burn=false;};
void ten_seconds(const Tracked&z,Id id,const Slip*did,bool burn,float dt,double t){static TenSeconds a;static int left=400;static double smoked=-9;if(!a.begin)a.begin=t;a.ticks++;a.shortest=std::min(a.shortest,dt);a.longest=std::max(a.longest,dt);a.flags+=burn!=a.burn;a.burn=burn;
 for(int i=0;i<10;i++){if(z.os[i]<0)continue;auto&w=a.w[i];const Wheel&r=z.r[i];const float k=did[i].amount,v=k>.02f||did[i].scuff>.02f?did[i].speed:0,h=heat_known(id,i);w.n++;w.no[r.no]++;w.from[r.source]++;w.changes+=w.last>=0&&w.last!=r.source;w.last=r.source;w.lo=std::min(w.lo,v);w.hi=std::max(w.hi,v);w.sum+=v;w.least=std::min(w.least,k);w.most=std::max(w.most,k);w.all+=k;w.cold=std::min(w.cold,h);w.hot=std::max(w.hot,h);
  if(k<=.02f){if(w.was)w.down=t;w.was=false;}else if(k>.2f){if(!w.was&&t-w.down<.3)w.back++;w.was=true;}a.skid=std::max(a.skid,k);if(k>.05f)smoked=t;}
 smoking=t-smoked<.5;if(t-a.begin<10)return;int m[MISSES];for(int i=0;i<MISSES;i++)m[i]=missed[i].exchange(0);const int p=pictures.exchange(0),q=smoky.exchange(0);
 if(a.skid>.05f&&left>0){left--;write_log("10 s of the own car: %d looks (%.0f a second, %.0f to %.0f ms), burnout flag changed %dx. %d pictures while the tires smoke, %d with smoke; without: %d no images, %d no camera, %d no car near the camera, %d still starting, %d odd size",a.ticks,a.ticks/(t-a.begin),a.shortest*1000,a.longest*1000,a.flags,p,q,m[IMAGES],m[CAMERA],m[PLACE],m[STARTING],m[SIZES]);
  for(int i=0;i<10;i++){const auto&w=a.w[i];if(!w.n)continue;write_log("  wheel %d: slips %.1f/%.1f/%.1f m/s, skid %.2f/%.2f/%.2f (lowest/average/highest), went to 0 and came back within 0.3 s %dx; readings: %d missing, %d leapt, %d stuck or jumping of %d; from record %d, bone %d, nothing %d, changed %dx; heat %.0f to %.0f",i,w.lo,w.sum/w.n,w.hi,w.least,w.all/w.n,w.most,w.back,w.no[1],w.no[2],w.no[3],w.n,w.from[1],w.from[2],w.from[0],w.changes,w.cold,w.hot);}}
 a={};a.begin=t;a.burn=burn;}
void game_frame(float real){records.new_frame();script.begin();slow_done=false;struct End{~End(){script.end();}}at_end;
 const double t=seconds_now();const float dt=game_time(real);t_game+=dt;Conf c;{std::lock_guard g(cmx);c=conf;}
 bool marche=c.active&&ready&&!broken&&t-seen_eval.load()<2; // the stock smoke only goes away while the new one works
 if((marche&&c.vanilla)!=van_pose||(van_pose&&t-t_van>4)){vanilla(marche&&c.vanilla);t_van=t;}
 static double t_last=-1;if(!c.active){t_last=-1;return;}
 // The clock on the wall runs on in a pause. What is known of the wheels is as old as it was, so nothing starts anew when the game goes on.
 if(t_last>=0){const double gap=t-t_last,away=dt<=0?gap:gap>.25&&passed_ms>=0&&passed_ms<500?gap-real:0;if(away>0)for(auto&x:tracked_all)x.second.vu+=away;}t_last=t;
 auto hand_over=[&](const Scene&s){Packet p;p.s=s;p.t=t;p.rate=rate_now;
 auto cam=ask_game<vise::Vec3>("CAMERA::GET_FINAL_RENDERED_CAM_COORD");auto rot=ask_game<vise::Vec3>("CAMERA::GET_FINAL_RENDERED_CAM_ROT",2);
 auto fov=ask_game<float>("CAMERA::GET_FINAL_RENDERED_CAM_FOV");
 if(!cam||!rot||!fov||!bon(vv(*cam))||!bon(vv(*rot))||!(*fov>1&&*fov<179)){
  cam=ask_game<vise::Vec3>("CAMERA::GET_GAMEPLAY_CAM_COORD");
  rot=ask_game<vise::Vec3>("CAMERA::GET_GAMEPLAY_CAM_ROT",2);
  fov=ask_game<float>("CAMERA::GET_GAMEPLAY_CAM_FOV");
 }
 p.cam=cam?vv(*cam):V{};
 if(cam&&rot&&fov){
  p.pose={vv(*rot),*fov,ask_game<float>("CAMERA::GET_FINAL_RENDERED_CAM_NEAR_CLIP").value_or(.1f),
   ask_game<float>("CAMERA::GET_FINAL_RENDERED_CAM_FAR_CLIP").value_or(5000.f),true};
 }
 std::lock_guard g(hmx);p.n=++nb;hist[nb%16]=std::move(p);};
 if(dt<=0&&a_last){Scene s=latest;s.dt=0;hand_over(s);return;}   // paused: nothing moves, only the camera may
 const bool in_air=t-drawn.load()<2;   // smoke to be seen: only then do people, objects and lamps matter to it
 auto ped=ask_game<Ent>("PLAYER::PLAYER_PED_ID");Scene s;s.dt=dt;bool ok=false;finder_state(c.o);
 bool inside=false;if(ped&&ped->valid()){In part(OWN_CAR);inside=ask_game<bool>("PED::IS_PED_IN_ANY_VEHICLE",*ped,false,false,false).value_or(false);
  if(inside){auto v=ask_game<Ent>("PED::GET_VEHICLE_PED_IS_USING",*ped,false);if(v&&v->valid()&&!(ai&&same_entity(*v,ma))){ma=*v;ai=true;const char*o[]={"wheel_lf","wheel_rf","wheel_lr","wheel_rr"};for(int i=0;i<4;i++)os[i]=ask_game<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",ma,jo(o[i])).value_or(-1);write_log("car: wheels %d %d %d %d",os[0],os[1],os[2],os[3]);}}
  Bounds g;if(ai&&!ask_game<bool>("ENTITY::DOES_ENTITY_EXIST",ma).value_or(false))ai=false;
  // On foot and away from the own car, or in something without wheels: the smoke of other vehicles is followed around the player.
  static bool on_foot=false;static V here;const bool rolling=ai&&measure(ma,s.own_car,g)&&g.wheels;V own_car_{};{auto p=c.o.otherCars>=.5f||c.o.gameLamps?ask_game<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",*ped,true):std::nullopt;if(p)own_car_=vv(*p);s.me=own_car_;s.on_foot=p&&!inside;const bool forward=on_foot;
   on_foot=c.o.otherCars>=.5f&&p&&bon(own_car_)&&len(own_car_)>.01f&&!(inside&&rolling)&&(!rolling||len(s.own_car.center-own_car_)>(on_foot?10.f:30.f));if(on_foot&&!forward)here=a_last?latest.own_car.center:own_car_;}
  if(on_foot){ok=true;V d=own_car_-here;const float l=len(d);here=l>150?own_car_:here+d*std::min(1.f,1.5f/std::max(l,.01f)); // glides over, so the smoke already in the air stays
   Vehicle m;m.center=here;m.forward={0,1,0};m.rightward={1,0,0};m.halfWidth=m.halfLength=m.halfHeight=.02f;s.own_car=m; /* no ID: it is no car */s.ground_=here.z-1;for(int i=0;i<4;i++){s.wheel_[i]=here+V{i%2?.02f:-.02f,i<2?.02f:-.02f,0};s.wheel_[i].z=s.ground_+.22f;s.groundShare[i]=0;}
   s.spin={};Weather w=read_weather(t);s.wind_=w.wind_;s.gust=w.gust;s.rain=w.rain;surroundings(s,c.o,dt,t,true);for(auto&a:s.others)if(!a.tires.empty()&&a.tires[0].dustShare>0){auto i=tracked_all.find(a.id);if(i!=tracked_all.end()){s.groundColor=ground_color(a.tires[0].ground_);break;}}}
  else if(rolling){ok=true;const bool driving=inside||c.o.otherCars>=.5f; /* somebody else may be driving it */ Vehicle&m=s.own_car;m.id=key_of(ma);auto&z=track_wheels(ma,m,g,t);turning_rate(z,m.forward,dt);leaning(ma,z,m,g,dt);axle_heights(ma,z,m,g,t);tire_sizes(ma,z,g);m.thin=g.leans;forces(ma,z,m,g,true,dt);for(int i=0;i<4;i++)s.patch[i]=z.patch[i];tell_sizes(ma,z,g);V base=m.center-V{0,0,(g.hi.z+g.lo.z)*.5f};float bas=base.z+g.lo.z;
   static const float gx[]={-1,1,-1,1},gy[]={1,1,-1,-1};bool reel=false,same[4]{}; /* same: the bone of its left neighbor. A motorcycle has one wheel in front and one behind */
   for(int i=0;i<4;i++){int b=os[i];if(b<0&&i%2)b=os[i-1],same[i]=b>=0;std::optional<vise::Vec3> w;if(b>=0)w=ask_game<vise::Vec3>("ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE",ma,b);V q{};
    if(w)q=vv(*w);if(w&&bon(q)&&len(q-m.center)<reach_of(g)){s.wheel_[i]=stands(z,same[i]?i-1:i,q,m.rightward);reel|=i>1;}else{s.wheel_[i]=base+m.rightward*(gx[i]*(m.halfWidth-.08f))+m.forward*((gy[i]>0?g.hi.y:g.lo.y)*.62f);s.wheel_[i].z=bas;}} // on the road
   s.ground_=reel?std::min(s.wheel_[2].z,s.wheel_[3].z):bas;if(reel&&g.leans&&air>0)s.ground_=std::min(s.ground_,std::min(s.wheel_[0].z,s.wheel_[1].z)); /* a stoppie: the rear wheel is not on the road */ V foot_at[4];for(int i=0;i<4;i++)foot_at[i]=s.wheel_[i];z.middle=m.center.z-s.ground_;
   if(reel&&air<.1f){V a=(s.wheel_[0]+s.wheel_[1]-s.wheel_[2]-s.wheel_[3])*.5f,b=(s.wheel_[1]+s.wheel_[3]-s.wheel_[0]-s.wheel_[2])*.5f;float la=dot(a,m.forward),lb=dot(b,m.rightward);if(la>.6f&&(lb>.5f||g.leans))slope_=m.forward*(a.z/la)+(lb>.5f?m.rightward*(b.z/lb):V{});}s.slope_=slope_;for(int i=0;i<4;i++)s.wheel_[i].z=std::max(s.wheel_[i].z,s.ground_-.1f)+.22f;
   float speed_=len(m.velocity);bool burn=ask_game<bool>("VEHICLE::IS_VEHICLE_IN_BURNOUT",ma).value_or(false);bool ground_=ask_game<bool>("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS",ma).value_or(true);air=ground_?0:air+dt;z.all_down=ground_;z.air=air;const bool none_=no_tires(g,z);if(g.make.plane)near_ground(z,m.center,speed_,t);
   {const Weather w=read_weather(t);if(in_air&&t>=z.lights_at){z.lights_at=t+.1;car_lights(ma,z,m);}static unsigned turn_=0;turn_++;const float foot_=inside?throttle():.75f;static GroundInfo la[4];float dm=0;const bool moving=m.velocity.x*m.velocity.x+m.velocity.y*m.velocity.y>1;
   
   // First what every wheel does, then whether it can be true, then the ground under each.
   Slip did[10];float dm_=0;V at[10]{};bool there[10]{};for(int i=0;i<10;i++){if(i<4)at[i]=s.wheel_[i],there[i]=true;else if(auto x=bone_where(ma,z.os[i]);x&&len(*x-m.center)<reach_of(g))at[i]=*x,there[i]=true;if(!there[i])continue;did[i]=i<4&&same[i]?Slip{}:i%2&&z.os[i]<0&&i<4?did[i-1]:tire_skid(ma,z,i,m,at[i],burn,foot_,dt);if(none_||(z.os[i]<0&&air>.15f))did[i].none();else if(z.os[i]>=0)tire_rules(ma,z,i,i<4?foot_at[i]:stands(z,i,at[i],m.rightward),g,speed_,did[i],dt,t);if(!driving)did[i].none();dm_=std::max(dm_,did[i].amount);}
   if(dm_>0&&nobody_spins(ma,z,speed_,t)){dm_=0;for(auto&q:did)q.none();}standing_smoke(ma,z,m,dm_,burn,true,t);steady_smoke(ma,z,m,did,dm_,dt);for(int i=0;i<10;i++)z.why[i]=did[i].why;ten_seconds(z,m.id,did,burn,dt,t);
   for(int i=0;i<4;i++){const Slip&q=did[i];const float d=q.amount;s.slide_[i]=d;s.puff[i]=z.puffs[i];s.spin[i]=q.speed;s.scuff[i]=q.scuff;s.rub[i]=q.rub;s.load[i]=z.load[i];if(d>dm){dm=d;s.sens=q.way;}
    if(d>0||(moving&&(la[i].g>WOOD||(turn_+i)%2==0))){GroundInfo n=ground_under(s.wheel_[i]+V{0,0,.6f});if(n.sure)la[i]=n;}if(i==2){if(w.wetness>.02f||w.snowing>.02f)check_roof(z,s.wheel_[2]-V{0,0,.22f},la[2],t,c.o.finder);else z.roofed=false;}
    const float mo=la[i].puddle?1.f:z.roofed?0.f:w.wetness,ne=z.roofed?0.f:w.snowing,water=z.water[i]=tire_wet(z.water[i],mo,speed_,d>0?q.speed:0,dt);s.groundShare[i]=ground_share(la[i].g,std::max(mo,water),ne,c.o);const Ground on=covered(la[i].g,ne);s.dustShare[i]=ground_dust(on,mo,ne);s.groundKind[i]=on;if(s.dustShare[i]>0||i==2)s.groundColor=ground_color(on);
    s.rollDust[i]=!driving||none_||(z.os[i]<0?air>.15f:!z.touch[i])?0:drive_dust(on,mo,ne,speed_,d,c.o.roadDust)*(on==SNOW?1.f:wet_stop(on,mo,c.o))*(i<2&&!c.o.allTiresDust?.35f:1.f)*(same[i]?0.f:1.f);s.wet[i]=std::max(mo,water);if(la[i].g<=WOOD)s.spin[i]*=1+.25f*std::max(mo,ne);s.body_[i]=(d>0||s.scuff[i]>0||s.rollDust[i]>0)&&on_body(ma,s.wheel_[i]-V{0,0,.22f},t);}
   for(int i=4;i<10;i++)if(there[i]){Tire p;p.nr=i;p.puff=z.puffs[i];p.patch=z.patch[i];p.load=z.load[i];const Slip&q=did[i];p.slide_=q.amount;p.spin=q.speed;p.scuff=q.scuff;p.rub=q.rub;p.sens=q.way;p.p=stands(z,i,at[i],m.rightward);p.p.z=std::max(p.p.z,s.ground_-.1f)+.22f;p.part=s.groundShare[2];p.dustShare=s.dustShare[2];p.ground_=s.groundKind[2];p.rollDust=z.touch[i]?std::max(s.rollDust[2],s.rollDust[3]):0;p.wet=s.wet[2];p.body=(p.slide_>0||p.scuff>0||p.rollDust>0)&&on_body(ma,p.p-V{0,0,.22f},t);m.tires.push_back(p);}} // trucks: every further wheel
   {Weather w=read_weather(t);s.wind_=w.wind_;s.gust=w.gust;s.rain=w.rain;s.rainHere=tracked_all[key_of(ma)].roofed?0:w.rain;}
   {In p2(WALLS);walls(s,ma,c.o,t,in_air);}surroundings(s,c.o,dt,t,false);}}
 if(ok){s.is_valid=true;latest=s;a_last=true;}else if(a_last){s=latest;s.dt=dt;s.slide_={};s.scuff={};s.rollDust={};s.body_={};s.own_car.tires.clear();s.own_car.velocity={};surroundings(s,c.o,dt,t,false);}else return;   // on foot the cars and people around still move the smoke
 {In part(PEOPLE);static double tp=0;static int kind=0;s.movers.clear();const bool slides=std::any_of(s.slide_.begin(),s.slide_.end(),[](float x){return x>.02f;});if(in_air||slides){if(my_turn(tp,.3,t)){kind^=1;listSmall(s.own_car.center,kind);}movers(s,dt,t);}}
 own_headlights(s);
 {const bool makes=std::any_of(s.slide_.begin(),s.slide_.end(),[](float x){return x>.02f;})||std::any_of(s.others.begin(),s.others.end(),[](auto&v){return std::any_of(v.tires.begin(),v.tires.end(),[](auto&p){return p.slide_>.02f;});});air_around(s,ma,c.o,t,in_air||makes,c.o.otherCars>=.5f);}
 {static double tf=0;static bool cold=false;if(t>=tf){tf=t+5;try{cold=ask_game<bool>("MISC::_GET_CURRENT_TEMPERATURE_IS_COLD").value_or(false);}catch(...){cold=false;tf=1e18;}}s.cold=cold;}   // cold air: the damp in the smoke condenses, it gets whiter
 sky(t);s.night_=night_;s.finder=finder_seen;latest=s;   // complete only now: a pause goes on showing exactly this, with its lamps and people
 tire_log(s,c.o,dt,t);hand_over(s);
}
bool tire_heat_known(Id id,Engine::TireState&o); // from the engine, below
// The tire log: off unless switched on in the settings. One line for each tire, ten times a second, of the own car and the three nearest others.
void tire_log(const Scene&s,const Options&o,float dt,double t){static double next=0,played=0;static long n=0;static bool begun=false;played+=dt;if(!o.tireLog||t<next||n>400000||!s.is_valid)return;next=t+.1;std::string all;if(!begun)all="time,game seconds,vehicle,distance m,km/h,frame ms,tire,rolls or spins over the road m/s,slides sideways m/s,sideways angle deg,wheel points deg,angle believed 0-1,weight on it,slides 0-1,scuffs 0-1,burning speed m/s,tread heat,inner heat,smoke 0-1,why\n";
 SYSTEMTIME c;GetLocalTime(&c);const auto put=[&](Id id,const Vehicle&v,bool mine){auto i=tracked_all.find(id);if(i==tracked_all.end())return;const Tracked&z=i->second;Engine::TireState h;const bool hot=tire_heat_known(id,h);static const char*N[]={"front left","front right","rear left","rear right","3rd left","3rd right","4th left","4th right","5th left","5th right"};
  for(int k=0;k<10;k++){if(z.os[k]<0)continue;const Wheel&w=z.r[k];float a=0,sc=0,sp=0;if(mine&&k<4)a=s.slide_[k],sc=s.scuff[k],sp=s.spin[k];else for(auto&p:v.tires)if(p.nr==k)a=p.slide_,sc=p.scuff,sp=p.spin;char b[400];
   snprintf(b,sizeof b,"%02d:%02d:%02d.%03d,%.2f,%s,%.0f,%.1f,%.1f,%s,%.2f,%.2f,%.1f,%.1f,%.2f,%.2f,%.2f,%.2f,%.2f,%.0f,%.0f,%.3f,%s\n",c.wHour,c.wMinute,c.wSecond,c.wMilliseconds,played,mine?"own car":id_text(id).c_str(),len(v.center-s.own_car.center),len(v.velocity)*3.6f,dt*1000,N[k],w.lon,w.side,w.angle*57.3f,k<2?w.steer*57.3f:0.f,k<2&&w.aimed?w.trust:1.f,z.load[k],a,sc,sp,hot?h.skin[k]:0.f,hot?h.core[k]:0.f,hot?h.smoke[k]:0.f,a<=.02f&&sc<=.02f&&hot&&h.smoke[k]>.004f?"grips, the rest fades":WHY[z.why[k]]);all+=b;n++;}};
 if(s.own_car.id)put(s.own_car.id,s.own_car,true);std::vector<std::pair<float,const Vehicle*>> d;for(auto&v:s.others)if(v.id&&!v.tires.empty())d.push_back({len(v.center-s.own_car.center),&v});std::sort(d.begin(),d.end(),[](auto&a,auto&b){return a.first<b.first;});for(size_t i=0;i<d.size()&&i<3;i++)put(d[i].second->id,*d[i].second,false);
 const bool first=!begun;begun=true;later([x=std::move(all),first]{std::ofstream f(folder_/L"Fluid Smoke Dynamics Tires.csv",first?std::ios::trunc:std::ios::app);f<<x;});}
inline bool projectPose(const Pose&p,V pos,float aspect,Camera&c){
 if(!p.valid||!bon(pos)||!bon(p.rot)||!(p.fov>1&&p.fov<179&&aspect>.1f&&aspect<10))return false;
 constexpr float rad=0.017453292519943295f;
 float pitch=p.rot.x,roll=p.rot.y,yaw=p.rot.z;
 V right{std::cos(yaw),std::sin(yaw),0};
 V forward{-right.y*std::cos(pitch),right.x*std::cos(pitch),std::sin(pitch)};
 V up=cross(right,forward);
 c.vz=1;c.pos=pos;c.forward=forward;c.rightward=right*std::cos(roll)-up*std::sin(roll);c.upper=cross(c.rightward,forward);
 c.py=1/std::tan(p.fov*.5f*rad);c.px=c.py/aspect;
 float n=p.nearZ>.001f&&p.nearZ<10?p.nearZ:.1f;
 float f=p.farZ>10&&p.farZ<1e7f?p.farZ:5000.f;
 c.a=n*f/(f-n);c.b=-n/(f-n);return true;
}

void VISE_CALL tick(void*,double dt){if(!host_.has_natives()||!(dt>0))return;static double ref=0;try{game_frame(float(std::min(dt,.1)));}catch(...){if(!ref)write_log("error on the game side");ref=1;}}
// ---------------------------------------------------------------- image side
using Eval=unsigned(*)(ID3D12GraphicsCommandList*,const void*,void*,void*);Eval original_eval=nullptr;
// What the program this runs in is called. Only for the write_log: nothing depends on it.
const char*launcher(){static const char*n=[]{wchar_t f[MAX_PATH]{};const DWORD k=GetModuleFileNameW(nullptr,f,MAX_PATH);if(!k||k>=MAX_PATH)return "launcher";std::wstring s=std::filesystem::path(f).stem().wstring();for(auto&c:s)c=(wchar_t)towlower(c);return s.find(L"vodka")!=s.npos?"Vodka":s.find(L"lmb")!=s.npos||s.find(L"larpmorebetter")!=s.npos?"LMB":"launcher";}();return n;}
struct MapEntry{void*p;template<class F>F f(int i){return ((F*)*(void***)p)[i];} // function order: NVIDIA's own, checked against running launchers
 void*res(const char*n){void*r=nullptr;return f<unsigned(*)(void*,const char*,void**)>(9)(p,n,&r)==1?r:nullptr;}void*ptr(const char*n){void*r=nullptr;return f<unsigned(*)(void*,const char*,void**)>(8)(p,n,&r)==1?r:nullptr;}
 unsigned u(const char*n){unsigned r=0;return f<unsigned(*)(void*,const char*,unsigned*)>(12)(p,n,&r)==1?r:0;}void put_on(const char*n,void*r){f<void(*)(void*,const char*,void*)>(1)(p,n,r);}};
std::atomic<bool> ending{false};Engine&engine=*new Engine; /* its images are not given back while a closing game takes everything apart anyway */ float heat_known(Id id,int i){return engine.tread_heat(id,i);}bool tire_heat_known(Id id,Engine::TireState&o){return engine.tire_state(id,o);}std::mutex rmx;std::atomic<int> state_{0};thread_local int depth_=0;double t_img=0;float mv[4][4],mc[4][4];double t_mat=-1e9;uint64_t seen_n=0;double t_n=0;uint64_t frames_done=0;double cpu=0;
void say_once(const char*c,const char*f,...){static std::mutex m;static std::unordered_map<std::string,int> d;std::lock_guard g(m);if(d[c]++)return;char b[400];va_list a;va_start(a,f);vsnprintf(b,400,f,a);va_end(a);write_log("%s",b);}
bool camera(MapEntry k,Camera&c){double t=seconds_now();auto*a=(float*)k.ptr("WorldToViewMatrix"),*b=(float*)k.ptr("ViewToClipMatrix");if(a&&b){memcpy(mv,a,64);memcpy(mc,b,64);t_mat=t;}else if(t-t_mat>.15){return false;}
 float w=mc[2][3];if(std::abs(std::abs(w)-1)>.01f||mc[0][0]<=0||mc[1][1]<=0)return false;V r{mv[0][0],mv[1][0],mv[2][0]},u{mv[0][1],mv[1][1],mv[2][1]},f{mv[0][2],mv[1][2],mv[2][2]};if(std::abs(len(r)-1)>.02f||std::abs(len(f)-1)>.02f)return false;
 c.pos=(r*mv[3][0]+u*mv[3][1]+f*mv[3][2])*-1.f;c.rightward=r;c.upper=u;c.forward=f*w;c.px=mc[0][0];c.py=mc[1][1];c.a=mc[3][2];c.b=mc[2][2]/w;c.vz=w;look_x=c.forward.x;look_y=c.forward.y;return bon(c.pos)&&c.a!=0;}
// The game prepares the next frame while this one is rendered: use the reading whose camera matches.
double usual_tick=1/60.;
// How much game time this picture stands for. Steps too short for the simulation are saved up until they make a whole one, so very slow motion is as slow as it should be.
float picture_step(float real,bool pause,float rate,float speed){static float owed=0;if(pause)return 0;const float dt=owed+real*rate;if(dt*std::clamp(speed,.1f,3.f)<.001f){owed=dt;return 0;}owed=0;return std::min(dt,.12f);} /* the air takes at most .05 s of it at once (prepare), the tires all of it */
bool choose(Camera&c,Scene&s,bool&pause,float&rate,bool matrix,float aspect){std::lock_guard g(hmx);if(!nb)return false;double t=seconds_now();if(seen_n!=nb){if(t-t_n<.25)usual_tick+=(std::min(t-t_n,.1)-usual_tick)*.2;seen_n=nb;t_n=t;}rate=hist[nb%16].rate;pause=rate<=0||t-t_n>std::max(.05,3.5*usual_tick);if(!matrix){
  // Use a single tick for both vehicle geometry and the camera.
  const Packet& p=hist[nb%16];
  if(t-p.t>.25||!projectPose(p.pose,p.cam,aspect,c)){
   say_once("badpose","NoRR: invalid or stale game camera; skipping frame");return false;
  }
  s=p.s;look_x=c.forward.x;look_y=c.forward.y;
  say_once("pose","NoRR: VISE camera active, FOV %.2f aspect %.4f",p.pose.fov,aspect);
  return true;
 }
 say_once("matrix","DLSS camera matrices active");
 const Packet*m=nullptr;float md=1e9f;
 for(uint64_t i=0;i<(pause?1:8)&&i<nb;i++){auto&p=hist[(nb-i)%16];float d=len(p.cam-c.pos);if(d<md-.002f){md=d;m=&p;}}if(!m)return false;
 say_once("cal","image and game cameras: %.2f m apart, using the reading from %llu frames ago",md,(unsigned long long)(nb-m->n));if(md>40)return false;s=m->s;
 float v=len(s.own_car.velocity);if(!pause&&v>2){V d=s.own_car.velocity*(1/v);const float far_=v*.06f*std::min(rate,1.f);float k=std::clamp(dot(c.pos-m->cam,d),-far_,far_);V o=d*k;s.own_car.center=s.own_car.center+o;for(auto&r:s.wheel_)r=r+o;}return true;}
// Extra images the game gives DLSS Ray Reconstruction. A missing or odd one is left out and the smoke does without it.
ID3D12Resource*guide(MapEntry k,const char*n,UINT W,UINT H){auto*r=(ID3D12Resource*)k.res(n);if(!r)return nullptr;auto d=r->GetDesc();if(d.Dimension!=D3D12_RESOURCE_DIMENSION_TEXTURE2D||d.Width<W||d.Height<H||d.SampleDesc.Count>1||d.DepthOrArraySize!=1||(d.Flags&D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE))return nullptr;
 D3D12_FEATURE_DATA_FORMAT_SUPPORT f{Engine::readable(d.Format)};return engine.dev&&SUCCEEDED(engine.dev->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT,&f,sizeof f))&&(f.Support1&D3D12_FORMAT_SUPPORT1_SHADER_LOAD)?r:nullptr;}
// The image DLSS writes, if the smoke may touch it up.
ID3D12Resource*output(MapEntry k){auto*o=(ID3D12Resource*)k.res("Output");if(!o||!engine.dev)return nullptr;auto d=o->GetDesc();if(d.Dimension!=D3D12_RESOURCE_DIMENSION_TEXTURE2D||d.SampleDesc.Count>1||!(d.Flags&D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS))return nullptr;
 D3D12_FEATURE_DATA_FORMAT_SUPPORT f{Engine::readable(d.Format)};return SUCCEEDED(engine.dev->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT,&f,sizeof f))&&(f.Support2&D3D12_FORMAT_SUPPORT2_UAV_TYPED_LOAD)&&(f.Support2&D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE)?o:nullptr;}
void smoothing(ID3D12GraphicsCommandList*l,MapEntry k){std::lock_guard g(rmx);if(broken||!engine.opt.deband)return;auto*o=output(k);if(o){auto d=o->GetDesc();say_once("smooth","color banding removal on: output %ux%u, format %d",(unsigned)d.Width,(unsigned)d.Height,(int)d.Format);engine.smooth_out(l,o);}else say_once("smooth","color banding removal not possible: this output image cannot be changed");}
bool smoothing_kept(ID3D12GraphicsCommandList*l,void*p){__try{smoothing(l,MapEntry{p});return true;}__except(EXCEPTION_EXECUTE_HANDLER){broken=true;return false;}}
// NOT PROVEN YET (drive of 2026-12-25 has to show it): that the angle in the list is the half angle of the cone in degrees. Lights without one shine to the side they point to.
// Headlights and the flashlight throw a pattern that stands in none of the game's lists. Until it is measured, no beam of theirs is drawn in the smoke: only what comes back from the road and the walls they light.
bool has_beam(const real::Light&q,const Scene&s){if(q.car)return real::headlight(q);return s.on_foot&&len(V{q.pos.x,q.pos.y,q.pos.z}-s.me)<1.3f;}
float real_limit(const real::Light&q){return q.angle<=0?(q.car?-1.f:0.f):std::cos(std::min(q.angle,179.f)*.01745329f);}
sun::Source game_sun;
// The game's sun or moon for this picture. The picture DLSS gets is darkened by the game: 256 times in daylight, not at all in full night, as measured in the recordings of 2026-12-26 and written in the game's own settings
// (visualsettings.dat, Exposure.Compression: 1 below an average of 0.1, 256 above 300). In between the way it changes is not known yet: no direct light there. What the road shows is written to the write_log instead.
void real_sun(ID3D12GraphicsCommandList*l,Scene&s,const Camera&cam,const Options&o,float dt){static float share=0;static bool was=false;const bool on=o.realSun&&o.sunStrength>0;game_sun.want(on);engine.watch=on;if(on!=was){was=on;if(!on)share=0;}if(!on)return;if(!game_sun.images.hook(l))return;game_sun.images.next_frame();
 const sun::Light q=game_sun.read(cam.pos.z);const float dark=!q.average_ok?0.f:q.average>=300?256.f:q.average<=.1f?1.f:0.f;const bool good=q.on&&!q.old&&dark>0;static float held=256,off=9;if(good)held=dark;off=good?0.f:off+dt;share=std::clamp(share+(good?dt:q.old||off>.5f?-dt:0.f)/1.5f,0.f,1.f); /* one reading that is missing or odd does not count */ if(!q.on)share=0;
 auto&u=s.sun;u.on=q.on;u.maps[0]=q.maps[0];u.maps[1]=q.maps[1];u.newest=q.newest;u.to={q.to[0],q.to[1],q.to[2]};u.whole=V{q.power[0],q.power[1],q.power[2]}*(1/sun::PI);u.color=u.whole*(o.sunStrength/held);u.share=share;for(int i=0;i<4;i++)u.cams[i]=q.cams[i];
 // The same as numbers in a small file of its own: four times a second while the brightness changes, else every ten seconds.
 {static double go=0,rest=0,begun=0;static float was_=0;static int n=0,why=-1;const double t=seconds_now();const auto&e=engine.sunSeen;if(t>=go&&n<60000&&(t>=rest||q.why!=why||std::abs(q.average-was_)>.005f*was_)){if(!begun)begun=t;go=t+.25;rest=t+10;was_=q.average;why=q.why;SYSTEMTIME c;GetLocalTime(&c);char b[512];
  snprintf(b,sizeof b,"%02d:%02d:%02d,%.2f,%s,%.6g,%.3f,%.6g,%.5f,%.4f,%.4f,%.4f,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.3f,%.2f,%.2f,%.0f,%.0f,%.0f,%.3f,%.3f,%d,%d,%d\n",c.wHour,c.wMinute,c.wSecond,t-begun,q.moon?"moon":"sun",q.average,std::asin(std::clamp(q.height,-1.f,1.f))*57.29578f,q.lux,q.factor,q.tint[0],q.tint[1],q.tint[2],q.power[0],q.power[1],q.power[2],e.strength,e.color[0],e.color[1],e.color[2],e.match,e.sure,share,e.places,e.pick[0],e.pick[1],e.pick[2],e.pick[3],q.why,q.newest,q.maps[0]?(int)q.maps[0]->GetDesc().Width:0);
  later([x=std::string(b),first=!n++]{std::ofstream f(folder_/L"Fluid Smoke Dynamics Light.csv",std::ios::app);if(first)f<<"time,seconds,light,average brightness,height deg,lux,factor,tint r,tint g,tint b,power r,power g,power b,seen on the road,seen r,seen g,seen b,match,images fit,share in smoke,places,camera,image,score 0,score 1,missing,newest,image size\n";f<<x;});}}
 if(!q.on)return;
 // For solving dusk and dark places from normal driving: when the average moved by a tenth, or once a minute, at most every two seconds.
 static double next=0,again=0;static float last=0;static int lines=0;const double t=seconds_now();const auto&e=engine.sunSeen;if(t>=next&&lines<4000&&(t>=again||std::abs(q.average-last)>.3f*last)){next=t+2;again=t+60;last=q.average;lines++;const float whole=.2126f*u.whole.x+.7152f*u.whole.y+.0722f*u.whole.z;
  write_log("%s: average brightness %.4g, light %.4g lux (%.3f %.3f %.3f), height %.1f deg, in the smoke %.0f%%, shadow images %s; the road shows it %.4g strong (match %.2f), so the picture is darkened %.4g times",q.moon?"moon":"sun",q.average,whole*sun::PI,q.power[0],q.power[1],q.power[2],std::asin(std::clamp(q.height,-1.f,1.f))*57.29578f,share*e.sure*100,e.sure>.5f?"fit":"do not fit (yet)",e.strength,e.match,e.match>.6f&&e.strength>0?whole/e.strength:0.f);}}
bool draw(ID3D12GraphicsCommandList*l,MapEntry k,bool forward,ID3D12Resource*&stock_replaced,bool&ap){
 auto*co=(ID3D12Resource*)k.res("Color"),*de=(ID3D12Resource*)k.res("Depth");if(!co||!de){if(forward&&smoking)missed[IMAGES]++;return false;}if(forward){seen_eval=seconds_now();say_once("ap","first DLSS call received");}
 Conf c;{std::lock_guard g(cmx);c=conf;}if(!c.active||broken)return false;ap=c.after_dlss;if(forward==c.after_dlss)return false;const auto without=[&](Miss m){if(smoking)missed[m]++;return false;};if(smoking)pictures++;
 int e=state_.load();if(e==0){ComPtr<ID3D12Device> d;if(FAILED(l->GetDevice(IID_PPV_ARGS(&d))))return false;state_=1;{std::lock_guard g(threads.m);if(ending)return false;threads.starter=std::thread([d]{bool r=false;try{r=engine.init(d.Get());}catch(...){}if(r){write_log("smoke engine ready");state_=2;ready=true;}else{write_log("smoke engine failed: %s",engine.error_text.c_str());broken=true;}});}return without(STARTING);}if(e!=2)return without(STARTING);
 double t0=seconds_now();std::lock_guard g(rmx);Camera cam;Scene s;bool pause=false;float rate=1;const bool matrix=camera(k,cam)&&bon(cam.forward)&&bon(cam.upper)&&bon(cam.rightward)&&std::isfinite(cam.a)&&std::isfinite(cam.b)&&std::isfinite(cam.px)&&std::isfinite(cam.py);static uint32_t offs=off_no;if(offs!=off_no){offs=off_no;engine.wipe();write_log("switched off and on: all smoke, haze and measured light was thrown away");}
 UINT W=k.u("DLSS.Render.Subrect.Dimensions.Width"),H=k.u("DLSS.Render.Subrect.Dimensions.Height");auto dc=co->GetDesc(),dd=de->GetDesc();if(!W||!H){W=UINT(dc.Width);H=dc.Height;}if(W>dc.Width||H>dc.Height||W>dd.Width||H>dd.Height||dc.SampleDesc.Count>1||dd.SampleDesc.Count>1||W<64||H<64){say_once("size","unexpected sizes, no smoke");return without(SIZES);}
 if(!choose(cam,s,pause,rate,matrix,float(W)/H))return without(matrix?PLACE:CAMERA);if(const uint32_t no=finder_no;!c.o.finder||s.finder!=no){open_air(s);s.finder=no;} /* found before it was switched off */
 const float whole=float(std::clamp(t0-t_img,0.,.12)),shown=std::min(whole,.05f);float dt=whole;t_img=t0;if(pause)dt=0;s.clock=std::min(dt,shown);dt=s.dt=picture_step(dt,pause,rate,c.o.speed); /* the smoke lives in game time; only the measuring of the light goes by the clock */ engine.reg=c.r;engine.opt=c.o;engine.iter=UINT(c.iter);engine.guides={};
 {auto&u=engine.guides;u.albedo=guide(k,"DLSS.Input.DiffuseAlbedo",W,H);u.specular=guide(k,"DLSS.Input.SpecularAlbedo",W,H);u.normals=guide(k,"GBuffer.Normals",W,H);u.packed=k.u("DLSS.Roughness.Mode")==1;if(!u.packed)u.roughness=guide(k,"GBuffer.Roughness",W,H);
  say_once("guides","from the game: surface color %s, reflectance %s, normals %s, roughness %s; night %.2f",u.albedo?"yes":"NO (light is estimated)",u.specular?"yes":"no",u.normals?"yes":"no",u.packed?"in normals":u.roughness?"yes":"no",s.night_);}
 // The game's own lights, read now and not a frame ago. By day the sun is thousands of times stronger, so none of this is done then.
 if(c.o.gameLamps&&s.night_>.05f){real::Told w;w.cam={cam.pos.x,cam.pos.y,cam.pos.z};w.speed=len(s.own_car.velocity);w.lit=s.heads.lit;for(int k=0;k<2;k++)w.head[k]={s.heads.pos[k].x,s.heads.pos[k].y,s.heads.pos[k].z};real_lights.tell(w);
  static std::vector<real::Light> v;if(real_lights.lights(v,s.clock)){const V a=engine.c.BMin,b=engine.c.BMax,m=(a+b)*.5f;const bool box=len(b-a)>1&&len(m-s.own_car.center)<60;const V at=box?m:s.own_car.center;real::pick(v,{at.x,at.y,at.z},box?std::min(len(b-a)*.35f,20.f):6.f,16,4);
   for(auto&q:v){RealLamp p;p.pos={q.pos.x,q.pos.y,q.pos.z};p.dir={q.dir.x,q.dir.y,q.dir.z};p.color=V{q.color.x,q.color.y,q.color.z}*(q.strength*q.weight);p.reach=q.reach;p.limit=real_limit(q);p.air=has_beam(q,s)?0.f:1.f;p.car=q.car||q.moves;s.real.push_back(p);}s.realShare=real_lights.share()*std::clamp((s.night_-.05f)/.1f,0.f,1.f);}}
 real_sun(l,s,cam,c.o,shown);
 {auto*o=output(k);engine.output11=o&&o->GetDesc().Format==DXGI_FORMAT_R11G11B10_FLOAT;}
 if(!engine.prepare(s,cam,W,H,c.after_dlss?DXGI_FORMAT_UNKNOWN:DXGI_FORMAT_R16G16B16A16_FLOAT))return false;if(engine.only){engine.look(l,co,de);return false;} /* no smoke: only a look at the light, so it is known when smoke comes */
 say_once("fmt","first smoke frame: %ux%u, color format %d, depth format %d, %s DLSS",W,H,(int)dc.Format,(int)dd.Format,c.after_dlss?"after":"before");
 if(c.after_dlss){auto*o=(ID3D12Resource*)k.res("Output");if(!o||!(o->GetDesc().Flags&D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS))return false;engine.after_dlss(l,co,de,o,dt>0);}else stock_replaced=engine.forward(l,co,de,dt>0);
 drawn=t0;frames_done++;if(smoking)smoky++;cpu+=seconds_now()-t0;if(frames_done%1800==0)write_log("%llu smoke frames, %.3f ms of CPU and %.2f ms of GPU time per frame, quality %.0f%%",(unsigned long long)frames_done,cpu/frames_done*1000,engine.gpuMs,engine.brake*100);return true;}
bool kept(ID3D12GraphicsCommandList*l,void*p,bool av,ID3D12Resource**r,bool*ap){__try{return draw(l,MapEntry{p},av,*r,*ap);}__except(EXCEPTION_EXECUTE_HANDLER){broken=true;return false;}}
unsigned detour(ID3D12GraphicsCommandList*l,const void*h,void*p,void*cb){if(depth_||!l||!p||broken)return original_eval(l,h,p,cb);struct G{G(){depth_++;}~G(){depth_--;}}g;
 ID3D12Resource*r=nullptr;bool ap=false;bool d=kept(l,p,true,&r,&ap);MapEntry k{p};void*anc=nullptr;if(d&&r){anc=k.res("Color");k.put_on("Color",r);}unsigned res=original_eval(l,h,p,cb);if(anc)k.put_on("Color",anc);
 if(!d&&ap&&res==1){bool x;d=kept(l,p,false,&r,&x);}
 if(d&&res==1)smoothing_kept(l,p);if(broken)say_once("broken","safety stop: the smoke turned itself off, the game carries on");return res;}
void**eval_slot=nullptr;
// The launcher keeps its six NGX functions side by side in its data. Only the "evaluate" entry is replaced:
// the start of the driver function, already changed by DLSS 5 NR and MFG Unlocker, is left alone.
// GetProcAddress as the program sees it: another mod may hand it different addresses than ours.
using Proc=FARPROC(WINAPI*)(HMODULE,LPCSTR);Proc proc_launcher(){auto*b=(uint8_t*)GetModuleHandleW(nullptr);auto*nt=(IMAGE_NT_HEADERS*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);auto&d=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];if(!d.VirtualAddress)return nullptr;
 for(auto*i=(IMAGE_IMPORT_DESCRIPTOR*)(b+d.VirtualAddress);i->Name;i++){if(!i->OriginalFirstThunk)continue;auto*n=(IMAGE_THUNK_DATA*)(b+i->OriginalFirstThunk),*t=(IMAGE_THUNK_DATA*)(b+i->FirstThunk);for(;n->u1.AddressOfData;n++,t++)if(!IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal)&&!strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(b+n->u1.AddressOfData))->Name,"GetProcAddress"))return (Proc)t->u1.Function;}return nullptr;}
void**table_launcher(HMODULE ngx){static const char*nm[]={"NVSDK_NGX_D3D12_GetCapabilityParameters","NVSDK_NGX_D3D12_AllocateParameters","NVSDK_NGX_D3D12_DestroyParameters","NVSDK_NGX_D3D12_CreateFeature","NVSDK_NGX_D3D12_EvaluateFeature","NVSDK_NGX_D3D12_ReleaseFeature"};
 auto its=proc_launcher();void*f[6],*g[6];for(int i=0;i<6;i++){f[i]=(void*)GetProcAddress(ngx,nm[i]);g[i]=its?(void*)its(ngx,nm[i]):f[i];}auto*b=(uint8_t*)GetModuleHandleW(nullptr);auto*nt=(IMAGE_NT_HEADERS*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);auto*s=IMAGE_FIRST_SECTION(nt);
 for(int k=0;k<nt->FileHeader.NumberOfSections;k++){if(!(s[k].Characteristics&IMAGE_SCN_MEM_WRITE))continue;auto*a=(void**)(b+s[k].VirtualAddress);size_t n=s[k].Misc.VirtualSize/8;for(size_t i=0;i+6<=n;i++){int c=0;for(int q=0;q<6;q++)c+=a[i+q]&&(a[i+q]==f[q]||a[i+q]==g[q]);if(c<3||!a[i+4])continue;
  MEMORY_BASIC_INFORMATION m;if(!VirtualQuery(a[i+4],&m,sizeof m)||!(m.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))continue;write_log("%s DLSS table found (%d of 6 functions recognized)",launcher(),c);return a+i+4;}}return nullptr;}
bool by_detour(void*f){auto i0=MH_Initialize();if(i0!=MH_OK&&i0!=MH_ERROR_ALREADY_INITIALIZED)return false;auto a=MH_CreateHook(f,(void*)&detour,(void**)&original_eval);auto b=a==MH_OK?MH_EnableHook(f):a;if(b==MH_OK){write_log("connected to DLSS by detour");return true;}
 auto*c=(uint8_t*)f;write_log("detour refused (%d), function starts with: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x",(int)b,c[0],c[1],c[2],c[3],c[4],c[5],c[6],c[7],c[8],c[9],c[10],c[11],c[12],c[13],c[14],c[15]);original_eval=nullptr;return false;}
void wait_for_dlss(){for(int i=0,vu=0;i<3600&&!ending;i++){{std::unique_lock g(jmx);if(ends_cv.wait_for(g,std::chrono::milliseconds(250),[]{return worker_ends;}))return;}HMODULE m=GetModuleHandleW(L"_nvngx.dll");if(!m)m=GetModuleHandleW(L"nvngx.dll");if(!m)continue;
  if(void**c=table_launcher(m)){original_eval=(Eval)*c;eval_slot=c;if(InterlockedCompareExchangePointer(c,(void*)&detour,(void*)original_eval)==(void*)original_eval){write_log("connected to the DLSS of %s",launcher());return;}eval_slot=nullptr;}
  if(++vu==SMOKE_WAIT){write_log("DLSS table of %s not found, trying a detour",launcher());if(void*f=(void*)GetProcAddress(m,"NVSDK_NGX_D3D12_EvaluateFeature"))if(by_detour(f))return;}}
 if(!ending)write_log("DLSS never found: no smoke");}
}
// Nothing here ever waits. The process ends: all other threads are gone already, so the last lines of the write_log are written, unless one of them was cut off in the middle of it.
// Only the mod is unloaded: that happens after its threads are done (each of them keeps it loaded), so the images can go.
BOOL WINAPI DllMain(HMODULE h,DWORD r,LPVOID closing){if(r==DLL_PROCESS_ATTACH){own_dll=h;DisableThreadLibraryCalls(h);}else if(r==DLL_PROCESS_DETACH){if(closing){if(host_||worker_ends)try{last_words();}catch(...){}}else delete &engine;}return TRUE;}
VISE_PLUGIN_ENTRY(const vise_host_api_v1*host,vise_plugin_info_v1*info){
 vise::Host a(host);if(!host)return VISE_ERR_INVALID_ARG;
 // Only ABI 1.1 functions are used, so older VISE versions than the SDK built against are fine.
 if(host->abi_major!=1||host->abi_minor<1||host->size<offsetof(vise_host_api_v1,resolve_native_name)+sizeof(host->resolve_native_name))return VISE_ERR_ABI_MISMATCH;
 if(host_)return VISE_ERR_ALREADY_REGISTERED;if(auto s=vise::fill_info(info,"fluid-smoke-dynamics",SMOKE_VERSION_FULL,"fluid-smoke-dynamics");s!=VISE_OK)return s;info->abi_minor=1;
 wchar_t b[1024];GetModuleFileNameW(own_dll,b,1024);folder_=std::filesystem::path(b).parent_path();host_=a;if(auto s=a.register_tick(tick,nullptr,&tick_h);s!=VISE_OK){host_=vise::Host(nullptr);return s;}
 write_log("Fluid Smoke Dynamics " SMOKE_VERSION " Proper NoRR Test 1 loaded in %s",launcher()[0]=='l'?"an unknown launcher":launcher());read_settings();{std::lock_guard g(threads.m);threads.files=std::thread(work);threads.waiter=std::thread(wait_for_dlss);}real_lights.note=[](const std::string&s){write_log("%s",s.c_str());};real_lights.start(own_dll);game_sun.note=real_lights.note;game_sun.start(own_dll);return VISE_OK;}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*host){if(host_.get()!=host)return;ending=true;broken=true;if(eval_slot)InterlockedCompareExchangePointer(eval_slot,(void*)original_eval,(void*)&detour);else if(original_eval)MH_DisableHook(MH_ALL_HOOKS);(void)host_.unregister_tick(tick_h);host_=vise::Host(nullptr);real_lights.end();game_sun.end();{std::lock_guard g(jmx);worker_ends=true;}jcv.notify_all();ends_cv.notify_all();std::thread a,b,c;{std::lock_guard g(threads.m);a.swap(threads.files);b.swap(threads.waiter);c.swap(threads.starter);}for(auto*x:{&b,&c,&a})if(x->joinable())x->join();work_off();}
#ifdef SMOKE_TAP
extern "C" __declspec(dllexport) void test_lines(int n){for(int i=1;i<=n;i++)write_log("test line %d",i);}
#endif
