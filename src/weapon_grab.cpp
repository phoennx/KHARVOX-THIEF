#include "weapon_grab.hpp"
#include "weapon_grab_policy.hpp"
#include "alpha_settings.hpp"
#include "camera_hook.hpp"
#include "combat_control.hpp"
#include "first_person.hpp"
#include "native_hand_action.hpp"
#include "shoulder_grab.hpp"
#include <atomic>
#include <cstring>
#include <mutex>

namespace thief {namespace {
using circlevr::Pose;using circlevr::Quat;using circlevr::Vec3;
std::atomic<bool> ready{};
uintptr_t image(){return reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));}
uintptr_t ptr(uintptr_t a){uintptr_t p{};readField(a,p);return p;}
uintptr_t resolve(NativeObjectIdentity id){return resolveNativeIdentity(id,[](uintptr_t a,auto& v){return readField(a,v);});}
struct Request {NativeObjectIdentity owner;uint64_t session{},epoch{},tick{};};
struct Target {NativeObjectIdentity owner,weapon;uint64_t tick{};};
struct Taken {NativeObjectIdentity owner,weapon;uint32_t type{};uint64_t tick{};NativeObjectIdentity slots[2]{};};
std::mutex mutex;Request request;Target target;
bool poseValid(const Pose& p){
 const auto& q=p.orientation;const float n=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
 return std::isfinite(circlevr::length(p.position))&&n>.9f&&n<1.1f;
}
// NdGameObject locator: +130/+140 local to the parent cached at +110/+120.
bool worldPosition(uintptr_t object,Vec3& out){
 float f[16]{};if(!readMemory(object+0x110,f,sizeof(f)))return false;
 uint32_t index{},generation{},check{};
 if(readField(object+0x108,index)&&index<0x100000&&readField(object+0x10c,generation)){
  const auto parent=ptr(image()+gameRva(0x36d4080,0x386fd00)+uintptr_t(index)*8);
  float live[8]{};
  if(parent&&readField(parent+0x50,check)&&check==generation&&readMemory(parent,live,sizeof(live)))memcpy(f,live,sizeof(live));
 }
 const Pose parent{{f[4],f[5],f[6],f[7]},{f[0],f[1],f[2]}};
 if(!poseValid(parent))return false;
 out=parent.position+circlevr::rotate(parent.orientation,{f[8],f[9],f[10]});
 return std::isfinite(circlevr::length(out));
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
NativeObjectIdentity selectTarget(const NativePlayerSample& p,NativeObjectIdentity current){
 WeaponGrabView v;if(!grabView(p,v))return {};
 NativeObjectIdentity best;float bestScore=0;
 uintptr_t nearby[48]{};const int count=nearbyWeapons(v.hand.position,weaponGrabReachMetres*v.scale,nearby);
 for(int i=0;i<count;++i){
  const auto object=nearby[i];NativeObjectIdentity id{ptr(object+0xa8)};
  if(!readField(object+0xbc,id.generation)||resolve(id)!=object||id==slotWeapon(p,0)||id==slotWeapon(p,1))continue;
  Vec3 at;if(!worldPosition(object,at))continue;
  const float score=weaponGrabScore(v,at,id==current);
  if(score<0||(best.valid()&&score>=bestScore))continue;
  const auto control=weaponInteract(object);
  if(control&&available(control,object,playerIdentity(p))){best=id;bestScore=score;}
 }
 return best;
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
  if(requestControllerWeaponDraw(p,slot))logf("ALPHA distance grab draw slot=%d same=%d",slot,id==taken.weapon);
  taken={};return;
 }
}
}
bool weaponGrabTarget(const NativePlayerSample& p){
 std::lock_guard lock(mutex);const auto now=GetTickCount64();
 return target.weapon.valid()&&target.owner==playerIdentity(p)&&now-target.tick<=150;
}
void requestWeaponGrab(const NativePlayerSample& p,const hands::Snapshot& s){
 std::lock_guard lock(mutex);request={playerIdentity(p),s.session,s.bindingsEpoch,GetTickCount64()};
}
void processWeaponGrab(const NativePlayerSample& p){
 if(!ready)return;
 static thread_local bool delivering{};if(delivering)return; // native pickup can update the controller again
 const auto now=GetTickCount64();
 static Taken taken;
 drawTaken(p,taken,now);
 Request press;NativeObjectIdentity previous;
 {std::lock_guard lock(mutex);press=request;request={};previous=target.weapon;}
 const auto chosen=eligible(p)&&!taken.tick?selectTarget(p,previous):NativeObjectIdentity{};
 {std::lock_guard lock(mutex);target={playerIdentity(p),chosen,now};}
 if(!chosen.valid())return;
 if(chosen!=previous)hands::requestHaptic(weaponHand(p.body),.15f,20);
 const auto input=hands::latest();
 if(!press.tick||now-press.tick>150||press.owner!=playerIdentity(p)||press.session!=input.session||press.epoch!=input.bindingsEpoch)return;
 const auto weapon=resolve(chosen);const auto control=weapon?weaponInteract(weapon):0;if(!control)return;
 const bool loose=inventoryWeaponClass(image(),ptr(weapon),lostLegacy());
 taken={playerIdentity(p),chosen,loose?weaponType(weapon):0,now,{slotWeapon(p,0),slotWeapon(p,1)}};
 {std::lock_guard lock(mutex);target={};}
 delivering=true;
 // NdInteractControl::Interact, as the game itself calls it in states without
 // a pickup gesture. Ammo, inventory swap, sound and scripts stay native.
 reinterpret_cast<void(*)(uintptr_t,uintptr_t,uintptr_t,const void*)>(image()+gameRva(0x1b7d810,0x1c94670))(control,weapon,p.player,nullptr);
 delivering=false;
 hands::requestHaptic(weaponHand(p.body),.5f,45);
 logf("ALPHA distance grab weapon=%p type=%08x state=%s; native interact without pickup gesture",(void*)weapon,taken.type,p.state);
}
void installWeaponGrab(){
 const auto& s=alphaSettings();
 if(!s.distanceGrab||!s.holdGripWeapons||!s.firstPerson||!s.controllers||!s.armIK||alphaFlatTestEnabled())return;
 constexpr unsigned char interact[]{0x40,0x55,0x53,0x57,0x48,0x8d,0xac,0x24,0xc0,0xfc,0xff,0xff};
 constexpr unsigned char availability[]{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x40};
 constexpr unsigned char query[]{0x40,0x55,0x48,0x81,0xec,0x30,0x03,0x00,0x00,0x48,0x8d,0xac,0x24,0xa0,0x00,0x00,0x00,0x48,0x83,0xe5,0x80};
 unsigned char a[sizeof(interact)]{},b[sizeof(availability)]{},c[sizeof(query)]{};
 ready=readMemory(image()+gameRva(0x1b7d810,0x1c94670),a,sizeof(a))&&!memcmp(a,interact,sizeof(a))&&
  readMemory(image()+gameRva(0x1b83460,0x1c9a360),b,sizeof(b))&&!memcmp(b,availability,sizeof(b))&&
  readMemory(image()+gameRva(0x1db4110,0x1edbf30),c,sizeof(c))&&!memcmp(c,query,sizeof(c));
 logf("ALPHA distance grab installed=%d; native weapon query and pickup",bool(ready));
}
}
