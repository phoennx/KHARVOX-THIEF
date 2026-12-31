#include "weapon_grab.hpp"
#include "weapon_grab_policy.hpp"
#include "alpha_settings.hpp"
#include "camera_hook.hpp"
#include "combat_control.hpp"
#include "fast_weapon_switch.hpp"
#include "first_person.hpp"
#include "native_hand_action.hpp"
#include "shoulder_grab.hpp"
#include <safetyhook.hpp>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>

namespace thief {namespace {
using circlevr::Pose;using circlevr::Quat;using circlevr::Vec3;
std::atomic<bool> ready{},throwReady{},loadReady{};
uintptr_t image(){return reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));}
uintptr_t ptr(uintptr_t a){uintptr_t p{};readField(a,p);return p;}
uintptr_t resolve(NativeObjectIdentity id){return resolveNativeIdentity(id,[](uintptr_t a,auto& v){return readField(a,v);});}
struct Request {NativeObjectIdentity owner;uint64_t session{},epoch{},tick{};};
struct Target {NativeObjectIdentity owner,weapon;uint64_t tick{};LaserSightRay marker;};
struct Taken {NativeObjectIdentity owner,weapon;uint32_t type{};uint64_t tick{};NativeObjectIdentity slots[2]{};};
// A picked gun first flies from where it lay to the hand.
struct Flight {NativeObjectIdentity owner,weapon;Pose from,home,wrote;std::chrono::steady_clock::time_point start;float seconds{};uint32_t simulated{};unsigned steps{},resisted{};};
std::atomic<uint64_t> readyAt{};
std::mutex mutex;Request request;Target target;
bool poseValid(const Pose& p){
 const auto& q=p.orientation;const float n=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
 return std::isfinite(circlevr::length(p.position))&&n>.9f&&n<1.1f;
}
// NdGameObject locator: +130/+140 local to the parent cached at +110/+120.
struct Locator {Pose parent,local;};
bool readLocator(uintptr_t object,Locator& out){
 float f[16]{};if(!readMemory(object+0x110,f,sizeof(f)))return false;
 uint32_t index{},generation{},check{};
 if(readField(object+0x108,index)&&index<0x100000&&readField(object+0x10c,generation)){
  const auto parent=ptr(image()+gameRva(0x36d4080,0x386fd00)+uintptr_t(index)*8);
  float live[8]{};
  if(parent&&readField(parent+0x50,check)&&check==generation&&readMemory(parent,live,sizeof(live)))memcpy(f,live,sizeof(live));
 }
 out={{{f[4],f[5],f[6],f[7]},{f[0],f[1],f[2]}},{{f[12],f[13],f[14],f[15]},{f[8],f[9],f[10]}}};
 return poseValid(out.parent)&&poseValid(out.local);
}
Pose worldPose(const Locator& l){
 return {l.parent.orientation*l.local.orientation,l.parent.position+circlevr::rotate(l.parent.orientation,l.local.position)};
}
void writeLocal(uintptr_t object,const Pose& local){
 auto* f=reinterpret_cast<float*>(object+0x130);
 f[0]=local.position.x;f[1]=local.position.y;f[2]=local.position.z;
 f[4]=local.orientation.x;f[5]=local.orientation.y;f[6]=local.orientation.z;f[7]=local.orientation.w;
}
uint32_t weaponType(uintptr_t weapon){uint32_t type{};readField(weapon+gameRva(0x820,0x860),type);return type;}
NativeObjectIdentity slotWeapon(const NativePlayerSample& p,int slot){
 NativeObjectIdentity id;readField(p.weapon+0x148+16*slot,id.handle);readField(p.weapon+0x150+16*slot,id.generation);return id;
}
// The object's interact control, only for a loose firearm or a level weapon spawner.
uintptr_t weaponInteract(uintptr_t object){
 const auto method=ptr(ptr(object)+0x248);if(method<=image())return 0;
 const auto control=reinterpret_cast<uintptr_t(*)(uintptr_t)>(method)(object);
 const auto type=control?ptr(control):0;
 const bool loose=type==image()+gameRva(0x2876910,0x29bf4a8)&&inventoryWeaponClass(image(),ptr(object),lostLegacy());
 return loose||(type&&type==image()+gameRva(0x2955308,0x2aa6e90))?control:0;
}
// Native rule: enabled, not carried, and useful to this player.
bool available(uintptr_t control,uintptr_t object,NativeObjectIdentity player){
 struct alignas(16) Handle {uintptr_t node;uint64_t generation;} user{player.handle,player.generation};
 return reinterpret_cast<int(*)(uintptr_t,uintptr_t,const Handle*)>(image()+gameRva(0x1b83460,0x1c9a360))(control,object,&user)==1;
}
bool emptyHand(const NativePlayerSample& p){
 const auto loadout=controllerWeaponStartup(p);
 return !loadout.equipped()&&!weaponTransitionMode(loadout.mode);
}
bool eligible(const NativePlayerSample& p){
 const bool active=lostLegacy()?lostLegacyFirstPersonActive():firstPersonActive();
 return ready&&active&&!alphaFlatTestEnabled()&&!vrInputSuspended()&&p.player&&p.weapon&&emptyHand(p)&&
  shoulderGrabContext(p.state)&&!heavyWeaponState(p.state)&&!nativeHandAction(p);
}
bool grabView(const NativePlayerSample& p,WeaponGrabView& v){
 v.scale=alphaSettings().scale;
 return lostLegacy()?lostLegacyView(p,v.eye)&&lostLegacyHand(p,weaponHand(p.body),true,v.hand):
  firstPersonView(p,v.eye)&&firstPersonHand(weaponHand(p.body),true,v.hand);
}
// The spatial query behind the game's own pickup prompt, by process type.
int nearbyWeapons(Vec3 center,float radius,uintptr_t (&out)[48]){
 constexpr uint32_t types[]{0xc45de637,0x262e333b}; // ProcessWeaponBase, WeaponPickup
 alignas(16) const float sphere[4]{center.x,center.y,center.z,radius};
 const int count=reinterpret_cast<int(*)(const float*,const uint32_t*,int,uintptr_t*,int)>(image()+gameRva(0x1db4110,0x1edbf30))(sphere,types,2,out,48);
 return count<0?0:count>48?48:count;
}
NativeObjectIdentity selectTarget(const NativePlayerSample& p,NativeObjectIdentity current,LaserSightRay& marker){
 WeaponGrabView v;if(!grabView(p,v))return {};
 NativeObjectIdentity best;float bestScore=0;
 uintptr_t nearby[48]{};const int count=nearbyWeapons(v.hand.position,weaponGrabReachMetres*v.scale,nearby);
 for(int i=0;i<count;++i){
  const auto object=nearby[i];NativeObjectIdentity id{ptr(object+0xa8)};
  if(!readField(object+0xbc,id.generation)||resolve(id)!=object||id==slotWeapon(p,0)||id==slotWeapon(p,1))continue;
  Locator l;if(!readLocator(object,l))continue;
  const Vec3 at=worldPose(l).position;
  const float score=weaponGrabScore(v,at,id==current);
  if(score<0||(best.valid()&&score>=bestScore))continue;
  const auto control=weaponInteract(object);
  if(control&&available(control,object,playerIdentity(p))){
   best=id;bestScore=score;
   const auto forward=circlevr::rotate(v.hand.orientation,{0,0,1});
   marker={};marker.valid=marker.flashAttached=true;marker.from=v.hand.position+forward*(.1f*v.scale);marker.to=at+Vec3{0,.04f*v.scale,0};
   marker.flashAt=marker.from+forward*(.5f*circlevr::length(marker.to-marker.from));
  }
 }
 return best;
}
void loadPicked(uintptr_t weapon){
 short clip{},reserve{};
 if(!loadReady||!weapon||!inventoryWeaponClass(image(),ptr(weapon),lostLegacy())||
    !readField(weapon+gameRva(0x8c0,0x900),clip)||!readField(weapon+gameRva(0x8c2,0x902),reserve))return;
 const int capacity=reinterpret_cast<int(*)(uintptr_t)>(image()+gameRva(0x144ae80,0x1517dc0))(weapon);
 const auto loaded=loadPickedClip(capacity,clip,reserve);if(loaded.clip==clip)return;
 *reinterpret_cast<short*>(weapon+gameRva(0x8c0,0x900))=loaded.clip;
 *reinterpret_cast<short*>(weapon+gameRva(0x8c2,0x902))=loaded.reserve;
 logf("ALPHA picked gun loaded clip=%d->%d reserve=%d->%d",clip,loaded.clip,reserve,loaded.reserve);
}
// The native pickup chose the slot. Bring that gun into the waiting hand.
void drawTaken(const NativePlayerSample& p,Taken& taken,uint64_t now){
 if(!taken.tick)return;
 if(taken.owner!=playerIdentity(p)||now-taken.tick>1000||controllerWeaponStartup(p).equipped()){taken={};return;}
 for(int slot=0;slot<2;++slot){
  const auto id=slotWeapon(p,slot);const auto weapon=resolve(id);
  // A spawner fills a slot with a new gun. A duplicate gun only gives its
  // ammo: draw the one already carried.
  if(!weapon||(id!=taken.weapon&&id==taken.slots[slot]&&weaponType(weapon)!=taken.type))continue;
  loadPicked(weapon); // also the carried gun that took a duplicate's ammo
  if(requestControllerWeaponDraw(p,slot))logf("ALPHA distance grab draw slot=%d same=%d",slot,id==taken.weapon);
  taken={};return;
 }
}
// A gun dropped a moment ago is still simulated and Havok would put it back every
// frame. The game drives its rigid bodies in flight, as when a dropped gun comes to
// rest. The composite's own type (+50) stays "default" for guns: read each body.
constexpr int gameDriven=2,physicsDriven=3;
template<class F>void rigidBodies(uintptr_t object,F&& visit){
 const auto composite=ptr(object+0x238);uint32_t count{};if(!composite||!readField(composite+0x10,count))return;
 const auto bodies=ptr(composite+0x48);if(!bodies)return;
 for(uint32_t i=0;i<count&&i<32;++i)visit(i,bodies+uintptr_t(i)*gameRva(0x100,0x110));
}
uint32_t simulatedBodies(uintptr_t object){
 uint32_t mask{};
 rigidBodies(object,[&](uint32_t i,uintptr_t body){uint32_t flags{};if(readField(body+0xa0,flags)&&(flags>>13&3)==physicsDriven)mask|=1u<<i;});
 return mask;
}
void setMotionType(uintptr_t object,uint32_t mask,int type){
 // RigidBody::SetMotionType; Lost Legacy has a fourth argument.
 rigidBodies(object,[&](uint32_t i,uintptr_t body){if(mask>>i&1)reinterpret_cast<bool(*)(uintptr_t,int,float,bool)>(image()+gameRva(0x1bd8690,0x1cf1430))(body,type,0,false);});
}
bool startFlight(const NativePlayerSample& p,uintptr_t weapon,NativeObjectIdentity id,Flight& flight){
 WeaponGrabView v;Locator l;
 if(!inventoryWeaponClass(image(),ptr(weapon),lostLegacy())||!grabView(p,v)||!readLocator(weapon,l))return false;
 const auto from=worldPose(l);
 flight={playerIdentity(p),id,from,l.local,{},std::chrono::steady_clock::now(),weaponGrabFlightSeconds(circlevr::length(from.position-v.hand.position)/v.scale),simulatedBodies(weapon)};
 setMotionType(weapon,flight.simulated,gameDriven);
 return true;
}
enum class FlightStep {Flying,Arrived,Lost};
FlightStep fly(const NativePlayerSample& p,Flight& flight){
 const auto weapon=resolve(flight.weapon);WeaponGrabView v;Locator l;
 if(!weapon||!readLocator(weapon,l))return FlightStep::Lost;
 if(flight.owner!=playerIdentity(p)||!eligible(p)||!grabView(p,v)){
  writeLocal(weapon,flight.home);setMotionType(weapon,flight.simulated,physicsDriven);
  return FlightStep::Lost;
 }
 if(flight.steps&&circlevr::length(l.local.position-flight.wrote.position)>.01f*v.scale)++flight.resisted;
 const float t=std::chrono::duration<float>(std::chrono::steady_clock::now()-flight.start).count()/flight.seconds;
 if(t>=1){logf("ALPHA distance grab flight steps=%u seconds=%.3f simulated=%x now=%x resisted=%u",flight.steps,flight.seconds,flight.simulated,simulatedBodies(weapon),flight.resisted);return FlightStep::Arrived;}
 const auto world=weaponGrabFlight(flight.from,v.hand,t);
 const auto back=circlevr::conjugate(l.parent.orientation);
 flight.wrote={circlevr::normalize(back*world.orientation),circlevr::rotate(back,world.position-l.parent.position)};
 writeLocal(weapon,flight.wrote);++flight.steps;
 return FlightStep::Flying;
}
// A gun let go away from its holster. The native drop hands it to the physics
// (gravity, walls, floor); the native pickup puts it back in its slot.
struct Thrown {NativeObjectIdentity owner,weapon;uint64_t tick{},asked{};} thrown[2]; // one per slot
ThrowHistory throwHistory;
// Shared with the input thread: which slots wait for their gun, and when the
// player last reached for each.
std::atomic<bool> away[2]{};std::atomic<uint64_t> reachedAt[2]{};
struct Slots {NativeObjectIdentity owner,weapon[2]{},own[2]{};} slots; // own: the gun thrown or returned, not a find
safetyhook::InlineHook *detachHook{},*selectHook{};
thread_local bool returning{};
thread_local const ThrowMotion* throwing{};
void detach(uintptr_t object,float delay,const float* velocity,const float* spin,bool a,bool b){
 detachHook->call<void>(object,delay,velocity,spin,a,b);
 if(!throwing)return;
 // The drop limits a gun to 3 m/s: give it the hand's motion before its physics start.
 memcpy(reinterpret_cast<void*>(object+gameRva(0x580,0x590)),&throwing->velocity,12);
 memcpy(reinterpret_cast<void*>(object+gameRva(0x590,0x5a0)),&throwing->spin,12);
 // Native opt-out of the floating behavior, which also brakes the gun in the air.
 *reinterpret_cast<uint8_t*>(object+gameRva(0x680,0x690))|=0x80;
}
// The native pickup selects its gun, whatever the hand holds, or only stows it.
// A returned gun always takes the second path: the hand keeps what it has.
void selectPicked(uintptr_t control,int slot,uintptr_t weapon,bool draw,bool remember){
 if(returning)reinterpret_cast<void(*)(uintptr_t,int)>(image()+gameRva(0x101ea70,0x10a9d10))(control,slot);
 else selectHook->call<void>(control,slot,weapon,draw,remember);
}
bool throwHand(const NativePlayerSample& p,Pose& hand){
 return lostLegacy()?lostLegacyHand(p,weaponHand(p.body),true,hand):firstPersonHand(weaponHand(p.body),true,hand);
}
bool stored(const NativePlayerSample& p,NativeObjectIdentity id){return id==slotWeapon(p,0)||id==slotWeapon(p,1);}
void loadNewSlots(const NativePlayerSample& p){
 const bool known=slots.owner==playerIdentity(p);
 if(!known)slots={playerIdentity(p)};
 for(int slot=0;slot<2;++slot){
  const auto id=slotWeapon(p,slot);if(id==slots.weapon[slot])continue;
  slots.weapon[slot]=id;
  if(known&&id.valid()&&id!=slots.own[slot])loadPicked(resolve(id));
 }
}
void returnThrown(const NativePlayerSample& p,int slot,NativeObjectIdentity flying,uint64_t now){
 auto& gun=thrown[slot];if(!gun.weapon.valid())return;
 const bool same=gun.owner==playerIdentity(p);const auto weapon=resolve(gun.weapon);
 // The pickup, complete at once or an update later, fills the slot with a new gun
 // object, same ammo.
 if(!same||!weapon||gun.asked||stored(p,gun.weapon)||resolve(slotWeapon(p,slot))){
  const auto id=slotWeapon(p,slot);const bool back=same&&gun.asked&&resolve(id);
  if(back)slots.own[slot]=id;
  else if(same&&gun.asked&&now-gun.asked<1500)return;
  else if(same&&gun.asked&&weapon){gun.asked=0;return;} // refused: ask again
  if(back)hands::requestHaptic(weaponHand(p.body),.2f,25);
  const auto loadout=controllerWeaponStartup(p);
  const bool recalled=back&&thrownRecalled(now,gun.tick,reachedAt[slot]);
  logf("ALPHA thrown gun returned=%d slot=%d after %llums inHand=%d otherHeld=%d recalled=%d",back,slot,static_cast<unsigned long long>(now-gun.tick),loadout.equipped()&&loadout.weapon==id,loadout.equipped()&&loadout.weapon!=id,recalled);
  gun={};away[slot]=false;reachedAt[slot]=0;
  // The hand waits at the holster. If it opened meanwhile, the gun is stowed again.
  if(recalled&&!loadout.equipped())requestControllerWeaponDraw(p,slot);
  return;
 }
 if(!thrownDue(now,gun.tick,reachedAt[slot])||gun.weapon==flying||!shoulderGrabContext(p.state)||nativeHandAction(p))return;
 const auto control=weaponInteract(weapon);
 if(!control||!available(control,weapon,playerIdentity(p)))return; // retry while it lies there
 gun.asked=now;returning=true;
 reinterpret_cast<void(*)(uintptr_t,uintptr_t,uintptr_t,const void*)>(image()+gameRva(0x1b7d810,0x1c94670))(control,weapon,p.player,nullptr);
 returning=false;
 returnThrown(p,slot,flying,now); // often complete already: never load it as a find
}
}
bool releaseHeldWeapon(const NativePlayerSample& p,NativeObjectIdentity id,uint64_t releasedAt){
 Locator held;Pose hand;const auto weapon=resolve(id);
 const int slot=id==slotWeapon(p,0)?0:id==slotWeapon(p,1)?1:-1;
 const bool posed=throwReady&&slot>=0&&weapon&&readLocator(weapon,held)&&throwHand(p,hand);
 if(!dispatchFastHolster(p,id))return false;
 Locator stowed;
 if(!posed||resolve(id)!=weapon||slotWeapon(p,slot)!=id||!readLocator(weapon,stowed))return true;
 // The put-away moved the gun to its holster: drop it from the hand instead.
 const auto from=worldPose(held);const auto back=circlevr::conjugate(stowed.parent.orientation);
 writeLocal(weapon,{circlevr::normalize(back*from.orientation),circlevr::rotate(back,from.position-stowed.parent.position)});
 auto motion=throwHistory.release(releasedAt,alphaSettings().scale);
 motion.velocity=motion.velocity+circlevr::cross(motion.spin,from.position-hand.position);
 throwing=&motion;
 // WeaponControl::Drop, virtual 52: event, inventory slot and detach stay native.
 reinterpret_cast<void(*)(uintptr_t,int,bool)>(image()+gameRva(0x101cb20,0x10a7dc0))(p.weapon,slot,false);
 throwing=nullptr;
 thrown[slot]={playerIdentity(p),id,GetTickCount64()};slots.own[slot]=id;
 reachedAt[slot]=0;away[slot]=true;
 logf("ALPHA gun released slot=%d speed=%.2f spin=%.2f inSlot=%d; native drop and physics",slot,circlevr::length(motion.velocity)/alphaSettings().scale,circlevr::length(motion.spin),stored(p,id));
 return true;
}
bool recallThrownWeapon(int slot){
 if(slot<0||slot>1||!away[slot])return false;
 reachedAt[slot]=GetTickCount64();return true;
}
bool weaponGrabTarget(const NativePlayerSample& p){
 std::lock_guard lock(mutex);const auto now=GetTickCount64();
 return target.weapon.valid()&&target.owner==playerIdentity(p)&&now-target.tick<=150;
}
void weaponGrabReady(bool open){readyAt=open?GetTickCount64():0;}
LaserSightRay weaponGrabMarker(){
 const auto now=GetTickCount64();if(now-readyAt>150)return {};
 std::lock_guard lock(mutex);
 if(!target.weapon.valid()||now-target.tick>150)return {};
 auto marker=target.marker;marker.sampledAt=target.tick;return marker;
}
void requestWeaponGrab(const NativePlayerSample& p,const hands::Snapshot& s){
 std::lock_guard lock(mutex);request={playerIdentity(p),s.session,s.bindingsEpoch,GetTickCount64()};
}
void processWeaponGrab(const NativePlayerSample& p){
 if(!ready)return;
 static thread_local bool delivering{};if(delivering)return; // native pickup can update the controller again
 const auto now=GetTickCount64();
 static Taken taken;static Flight flight;
 if(Pose hand;throwReady&&throwHand(p,hand))throwHistory.add(hand,now);
 delivering=true;for(int slot=0;slot<2;++slot)returnThrown(p,slot,flight.weapon,now);delivering=false;
 loadNewSlots(p);
 drawTaken(p,taken,now);
 Request press;NativeObjectIdentity previous;
 {std::lock_guard lock(mutex);press=request;request={};previous=target.weapon;}
 const auto step=flight.weapon.valid()?fly(p,flight):FlightStep::Lost;
 if(step==FlightStep::Flying)return;
 const bool arrived=step==FlightStep::Arrived;
 LaserSightRay marker;
 const auto chosen=arrived?flight.weapon:eligible(p)&&!taken.tick?selectTarget(p,previous,marker):NativeObjectIdentity{};
 {std::lock_guard lock(mutex);target={playerIdentity(p),chosen,now,marker};}
 const uint32_t simulated=arrived?flight.simulated:0;
 flight={};
 if(!chosen.valid())return;
 if(!arrived&&chosen!=previous)hands::requestHaptic(weaponHand(p.body),.15f,20);
 const auto input=hands::latest();
 if(!arrived&&(!press.tick||now-press.tick>150||press.owner!=playerIdentity(p)||press.session!=input.session||press.epoch!=input.bindingsEpoch))return;
 const auto weapon=resolve(chosen);const auto control=weapon?weaponInteract(weapon):0;
 if(!control||!available(control,weapon,playerIdentity(p)))return;
 if(!arrived&&startFlight(p,weapon,chosen,flight))return;
 const bool loose=inventoryWeaponClass(image(),ptr(weapon),lostLegacy());
 taken={playerIdentity(p),chosen,loose?weaponType(weapon):0,now,{slotWeapon(p,0),slotWeapon(p,1)}};
 {std::lock_guard lock(mutex);target={};}
 delivering=true;
 // NdInteractControl::Interact, as the game itself calls it in states without
 // a pickup gesture. Ammo, inventory swap, sound and scripts stay native.
 reinterpret_cast<void(*)(uintptr_t,uintptr_t,uintptr_t,const void*)>(image()+gameRva(0x1b7d810,0x1c94670))(control,weapon,p.player,nullptr);
 delivering=false;
 // A refused pickup lets the gun fall again.
 if(simulated&&resolve(chosen)==weapon&&available(control,weapon,playerIdentity(p)))setMotionType(weapon,simulated,physicsDriven);
 hands::requestHaptic(weaponHand(p.body),.5f,45);
 logf("ALPHA distance grab weapon=%p type=%08x state=%s; native interact without pickup gesture",(void*)weapon,taken.type,p.state);
}
void installWeaponGrab(){
 const auto& s=alphaSettings();
 if(!s.distanceGrab||!s.holdGripWeapons||!s.firstPerson||!s.controllers||!s.armIK||alphaFlatTestEnabled())return;
 constexpr unsigned char interact[]{0x40,0x55,0x53,0x57,0x48,0x8d,0xac,0x24,0xc0,0xfc,0xff,0xff};
 constexpr unsigned char availability[]{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x40};
 constexpr unsigned char query[]{0x40,0x55,0x48,0x81,0xec,0x30,0x03,0x00,0x00,0x48,0x8d,0xac,0x24,0xa0,0x00,0x00,0x00,0x48,0x83,0xe5,0x80};
 constexpr unsigned char motion[]{0x48,0x8b,0xc4,0x57,0x48,0x81,0xec,0xc0,0x01,0x00,0x00,0x48,0xc7,0x44,0x24,0x58,0xfe,0xff,0xff,0xff,0x48,0x89,0x58,0x18,0x48,0x89,0x70,0x20};
 unsigned char a[sizeof(interact)]{},b[sizeof(availability)]{},c[sizeof(query)]{},d[sizeof(motion)]{};
 ready=readMemory(image()+gameRva(0x1b7d810,0x1c94670),a,sizeof(a))&&!memcmp(a,interact,sizeof(a))&&
  readMemory(image()+gameRva(0x1b83460,0x1c9a360),b,sizeof(b))&&!memcmp(b,availability,sizeof(b))&&
  readMemory(image()+gameRva(0x1db4110,0x1edbf30),c,sizeof(c))&&!memcmp(c,query,sizeof(c))&&
  readMemory(image()+gameRva(0x1bd8690,0x1cf1430),d,sizeof(d))&&!memcmp(d,motion,sizeof(d));
 logf("ALPHA distance grab installed=%d; native weapon query and pickup",bool(ready));
 if(!ready)return;
 constexpr unsigned char capacity[]{0x40,0x53,0x55,0x56,0x57,0x41,0x55,0x48,0x81,0xec,0x50,0x04,0x00,0x00};
 constexpr unsigned char drop[]{0x40,0x55,0x53,0x41,0x56,0x41,0x57,0x48,0x8d,0xac,0x24,0x68,0xfc,0xff,0xff,0x48,0x81,0xec,0x98,0x04,0x00,0x00};
 // xmm1 delay, velocity, spin, then store them and start the physics at once.
 constexpr unsigned char detachEntry[]{0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57,0x48,0x81,0xec};
 const auto same=[](uintptr_t rva,const unsigned char* bytes,size_t size){unsigned char now[32]{};return size<=sizeof(now)&&readMemory(image()+rva,now,size)&&!memcmp(now,bytes,size);};
 loadReady=same(gameRva(0x144ae80,0x1517dc0),capacity,sizeof(capacity));
 constexpr unsigned char selectEntry[]{0x40,0x55,0x56,0x41,0x54,0x48,0x8d,0xac,0x24,0x60,0xfc,0xff,0xff,0x48,0x81,0xec,0xa0,0x04,0x00,0x00};
 constexpr unsigned char stowEntry[]{0x48,0x89,0x6c,0x24,0x18,0x48,0x89,0x7c,0x24,0x20,0x41,0x56,0x48,0x83,0xec,0x20,0x48,0x8b,0x81,0x08,0x01,0x00,0x00,0x44};
 const auto detachAt=gameRva(0x1dabe50,0x1ed3630),selectAt=gameRva(0x101bbe0,0x10a6e70);
 if(s.weaponThrow&&same(gameRva(0x101cb20,0x10a7dc0),drop,sizeof(drop))&&same(detachAt,detachEntry,sizeof(detachEntry))&&
    same(selectAt,selectEntry,sizeof(selectEntry))&&same(gameRva(0x101ea70,0x10a9d10),stowEntry,sizeof(stowEntry))&&
    ptr(image()+gameRva(0x28fa708,0x2a47f90)+0x1a0)==image()+gameRva(0x101cb20,0x10a7dc0)){
  detachHook=new safetyhook::InlineHook(safetyhook::create_inline(reinterpret_cast<void*>(image()+detachAt),reinterpret_cast<void*>(detach),safetyhook::InlineHook::StartDisabled));
  selectHook=new safetyhook::InlineHook(safetyhook::create_inline(reinterpret_cast<void*>(image()+selectAt),reinterpret_cast<void*>(selectPicked),safetyhook::InlineHook::StartDisabled));
  throwReady=*detachHook&&*selectHook&&detachHook->enable()&&selectHook->enable();
 }
 logf("ALPHA picked guns loaded=%d; released guns thrown=%d",bool(loadReady),bool(throwReady));
}
}
