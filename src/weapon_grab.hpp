#pragma once
#include "gameplay_observer.hpp"
#include "controller_tracking.hpp"
namespace thief {
// Weapon under the empty weapon hand right now, published by the simulation.
bool weaponGrabTarget(const NativePlayerSample&);
void requestWeaponGrab(const NativePlayerSample&,const hands::Snapshot&);
// Simulation thread, from the owned weapon controller's native update.
void processWeaponGrab(const NativePlayerSample&);
void installWeaponGrab();
}
