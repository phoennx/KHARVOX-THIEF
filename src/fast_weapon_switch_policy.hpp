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
// Hold-grip weapons: the gun in hand changes only through the player's own
// draw. A native switch from a gun in hand to the other inventory gun, such
// as the automatic swap when the magazine and reserve run dry, is refused.
inline bool refuseNativeWeaponSwap(bool holdGrip,const WeaponStartupSample& loadout,int current,int target,bool playerDraw){
 return holdGrip&&!playerDraw&&loadout.equipped()&&(current==0||current==1)&&(target==0||target==1)&&target!=current;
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
