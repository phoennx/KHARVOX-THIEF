#pragma once
#include "gameplay_observer.hpp"
#include "controller_tracking.hpp"
#include "laser_sight.hpp"
namespace thief {
// Weapon under the empty weapon hand right now, published by the simulation.
bool weaponGrabTarget(const NativePlayerSample&);
// Input reports whether a squeeze would take that weapon now.
void weaponGrabReady(bool);
// Marker for the selected weapon, in native world units: from the hand to the
// weapon, with the curve's control point in flashAt. Invalid when nothing shows.
LaserSightRay weaponGrabMarker();
void requestWeaponGrab(const NativePlayerSample&,const hands::Snapshot&);
// Simulation thread, from the owned weapon controller's native update.
void processWeaponGrab(const NativePlayerSample&);
// Stow the held gun, then let it fall or fly from the hand with the motion the
// hand had at that time. It returns to its holster later. False when
// the native holster was refused; a gun that cannot be thrown is only stowed.
bool releaseHeldWeapon(const NativePlayerSample&,NativeObjectIdentity weapon,uint64_t releasedAt);
// The player reached for a thrown gun at its empty holster: bring it to the hand
// now. False when that slot does not wait for a thrown gun.
bool recallThrownWeapon(int slot);
void installWeaponGrab();
}
