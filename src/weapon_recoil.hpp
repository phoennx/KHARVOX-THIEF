#pragma once
#include "common/pose.hpp"
#include <cmath>
#include <cstdint>

namespace thief {
// Degrees off the controller's aim, as the game computes them for its camera:
// yaw to the right, pitch up. Zero without a fresh sample for this player.
struct RecoilAngles {float yaw{},pitch{};};
RecoilAngles nativeWeaponRecoil(uintptr_t player);
void installWeaponRecoil();

// The game recovers part of a burst, then drops the rest to zero at once: on a
// flat screen that remainder stays in the camera. A tracked gun has to come
// back to the hand, so ease the dropped remainder out instead of snapping.
struct RecoilKick {
 RecoilAngles native{},left{};
 RecoilAngles update(RecoilAngles now,float seconds){
  if(!std::isfinite(now.yaw)||!std::isfinite(now.pitch))now={};
  const float keep=std::exp(-(seconds>0?seconds:0)/.08f);
  left={left.yaw*keep,left.pitch*keep};
  if(!now.yaw&&!now.pitch){left.yaw+=native.yaw;left.pitch+=native.pitch;}
  native=now;
  return {native.yaw+left.yaw,native.pitch+left.pitch};
 }
};
// Turn the firing wrist so the barrel (muzzle +Z forward, +Y up, -X right)
// kicks in the gun's own frame: a gun held sideways kicks sideways.
inline circlevr::Quat recoilWrist(const circlevr::Quat& wrist,const circlevr::Quat& muzzle,RecoilAngles kick){
 using circlevr::Quat;
 constexpr float radians=.01745329252f;
 const auto turn=Quat::fromAxisAngle({0,1,0},-kick.yaw*radians)*Quat::fromAxisAngle({1,0,0},-kick.pitch*radians);
 return circlevr::normalize(muzzle*turn*circlevr::conjugate(muzzle)*wrist);
}
}
