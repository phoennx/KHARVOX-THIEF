#pragma once
#include "gameplay_observer.hpp"
namespace thief {
void installFastWeaponSwitch();
bool fastWeaponSwitchEligible(const NativePlayerSample&);
// Called only by the owned weapon-controller update. Uses native permission
// checks before taking the immediate attachment path; false means refused.
bool dispatchFastWeaponSwitch(const NativePlayerSample&,int slot);
// Same native request and checks as an animated holster (slot=-1), but the
// gun goes straight to its stowed locator. weapon is the gun the request bound.
bool dispatchFastHolster(const NativePlayerSample&,NativeObjectIdentity weapon);
}
