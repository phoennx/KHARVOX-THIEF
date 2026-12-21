#pragma once
#include "weapon_startup.hpp"
namespace thief {
inline bool fastSwitchLoadout(const WeaponStartupSample& s,int current){
 return s.known&&(current==-1||current==0||current==1)&&
  (s.mode==0||((s.mode==2||s.mode==4)&&s.equipped()));
}
// A request must still refer to exactly the inventory object validated by the
// native dispatcher. No stale address, NPC, special slot or native animation.
inline bool fastSwitchCommit(NativeObjectIdentity owner,NativeObjectIdentity liveOwner,
 NativeObjectIdentity target,NativeObjectIdentity liveTarget,int requested,int nativeSlot,
 const WeaponStartupSample& loadout,int current){
 return owner.valid()&&owner==liveOwner&&target.valid()&&target==liveTarget&&
  requested>=0&&requested<=1&&requested==nativeSlot&&requested!=current&&
  fastSwitchLoadout(loadout,current);
}
// Instant holster: the native slot=-1 request with no target, for exactly the
// gun the release bound, still equipped in a hand. No reload or other native
// animation is cut short (modes 2 and 4 only), and the gun must be a slot gun.
inline bool fastHolsterCommit(NativeObjectIdentity owner,NativeObjectIdentity liveOwner,
 NativeObjectIdentity weapon,int nativeSlot,bool nativeTargetEmpty,const WeaponStartupSample& loadout,int current){
 return owner.valid()&&owner==liveOwner&&weapon.valid()&&nativeSlot==-1&&nativeTargetEmpty&&
  (current==0||current==1)&&fastSwitchLoadout(loadout,current)&&loadout.equipped()&&loadout.weapon==weapon;
}
}
