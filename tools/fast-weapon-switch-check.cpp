#include "fast_weapon_switch_policy.hpp"
#include "manual_reload_policy.hpp"
#include <cstdio>
#include <stdexcept>
using namespace thief;
void check(bool value,const char* why){if(!value)throw std::runtime_error(why);}
int main(){try{
 const NativeObjectIdentity actor{1,7},target{2,8},old{3,9};
 WeaponStartupSample held{true,2,1,old,true};
 check(fastSwitchCommit(actor,actor,target,target,1,1,held,0),"owned pistol to rifle");
 held.mode=4;check(fastSwitchCommit(actor,actor,target,target,0,0,held,1),"aimed rifle to pistol");
 for(unsigned mode:{1u,3u,5u,6u,7u,8u,14u}){held.mode=mode;check(!fastSwitchCommit(actor,actor,target,target,1,1,held,0),"native reload/animation/action must not be interrupted");}
 held.mode=0;held.weapon={};held.attached=false;check(fastSwitchCommit(actor,actor,target,target,1,1,held,-1),"unarmed native draw");
 held={true,2,1,old,true};
 check(!fastSwitchCommit(actor,{1,8},target,target,1,1,held,0),"recycled player generation");
 check(!fastSwitchCommit(actor,actor,target,{2,9},1,1,held,0),"recycled target generation");
 check(!fastSwitchCommit(actor,actor,target,{4,8},1,1,held,0),"changed target handle");
 check(!fastSwitchCommit(actor,actor,target,target,1,0,held,0),"nested different-slot native request");
 check(!fastSwitchCommit(actor,actor,target,target,1,1,held,1),"do not restart same equipped slot");
 for(int slot:{-2,-1,2,3,5,16})check(!fastSwitchCommit(actor,actor,target,target,slot,slot,held,0),"no holster/special prop request");
 for(int current:{-2,3,5,20})check(!fastSwitchCommit(actor,actor,target,target,1,1,held,current),"no transition or authored prop takeover");
 held.attached=false;check(!fastSwitchCommit(actor,actor,target,target,1,1,held,0),"unsettled hand binding");
 held.attached=true;held.known=false;check(!fastSwitchCommit(actor,actor,target,target,1,1,held,0),"missing native loadout");
 {
  WeaponStartupSample gun{true,2,1,old,true};
  check(fastHolsterCommit(actor,actor,old,-1,true,gun,1),"instant holster of the bound rifle");
  gun.mode=4;check(fastHolsterCommit(actor,actor,old,-1,true,gun,0),"instant holster of an aimed pistol");
  for(unsigned mode:{0u,1u,3u,5u,6u,7u}){gun.mode=mode;check(!fastHolsterCommit(actor,actor,old,-1,true,gun,1),"no instant holster over a reload, transition or empty hands");}
  gun.mode=2;
  check(!fastHolsterCommit(actor,actor,target,-1,true,gun,1),"a newly drawn gun is never put away by an old release");
  check(!fastHolsterCommit(actor,actor,{},-1,true,gun,1),"unbound holster request");
  check(!fastHolsterCommit(actor,{1,8},old,-1,true,gun,1),"recycled player generation");
  for(int slot:{-2,0,1,5})check(!fastHolsterCommit(actor,actor,old,slot,true,gun,1),"only the native slot=-1 request");
  check(!fastHolsterCommit(actor,actor,old,-1,false,gun,1),"native holster has no target object");
  for(int current:{-2,-1,3,20})check(!fastHolsterCommit(actor,actor,old,-1,true,gun,current),"only an inventory slot gun");
  gun.attached=false;check(!fastHolsterCommit(actor,actor,old,-1,true,gun,1),"unsettled hand binding");
 }
 {
  WeaponStartupSample gun{true,2,1,old,true};
  check(refuseNativeWeaponSwap(true,gun,0,1,false),"empty pistol does not swap to the rifle");
  check(refuseNativeWeaponSwap(true,gun,1,0,false),"empty rifle does not swap to the pistol");
  gun.mode=3;check(refuseNativeWeaponSwap(true,gun,0,1,false),"refused while firing too");
  gun.mode=2;
  check(!refuseNativeWeaponSwap(true,gun,0,1,true),"the player's own draw still switches");
  check(!refuseNativeWeaponSwap(false,gun,0,1,false),"native swap kept without hold-grip");
  check(!refuseNativeWeaponSwap(true,gun,0,0,false)&&!refuseNativeWeaponSwap(true,gun,0,-1,false),"same slot and holster untouched");
  for(int target:{2,5,16})check(!refuseNativeWeaponSwap(true,gun,0,target,false),"special props untouched");
  check(!refuseNativeWeaponSwap(true,gun,-1,1,false),"no gun slot in hand");
  gun.mode=0;gun.weapon={};gun.attached=false;check(!refuseNativeWeaponSwap(true,gun,-1,1,false),"draw from empty hands untouched");
 }
 for(bool pending:{false,true}){
  ManualReloadPolicy p;ManualReloadKey a{{actor,1},old,4,5};
  p.controls(a,true,false,false,true,100);check(p.controls(a,true,true,true,true,110),"magazine picked up");
  if(pending){p.contact(false,120);p.contact(true,130);}
  const auto serial=p.serial;p.cancel();
  check(!p.visible()&&!p.reserved()&&p.serial!=serial&&!p.dispatch(141,false,true),"immediate cancellation revokes visual and insertion serial");
  p.accepted(true);check(!p.visible()&&!p.reserved(),"late old completion cannot revive magazine");
  auto b=a;b.weapon=target;
  check(!p.controls(b,true,true,true,true,150)&&!p.dispatch(151,false,true),"held grip cannot transfer magazine to new gun");
  check(!p.controls(a,true,true,true,true,160)&&!p.dispatch(161,false,true),"A-B-A cannot replay old insertion");
  p.controls(a,true,false,false,true,170);check(p.controls(a,true,true,true,true,180),"fresh shoulder press remains usable");
 }
 puts("Fast switch: native ownership/generation, slot/action restrictions, instant holster binding, magazine cancellation, late completion and held-grip roundtrip passed.");return 0;
}catch(const std::exception& e){fprintf(stderr,"FAIL: %s\n",e.what());return 1;}}
