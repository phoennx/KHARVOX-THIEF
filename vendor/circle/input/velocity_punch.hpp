#pragma once
// Extracted from KHARVOX CIRCLE src/motor/hand_policy.hpp.
// MIT license: licenses/CIRCLE-MIT.txt. Reference project unchanged.
// Only the include/Vec aliases are adapted; detector policy is unchanged.
#include "locomotion/locomotion_policy.hpp"
namespace circle::motor::hands {
using locomotion::Vec;using locomotion::length;using locomotion::finite;
struct VelocityPunchDetector {
 bool armed{};uint64_t lastPunch{};Vec velocity{};
 bool update(Vec measured,Vec /*forward*/,uint64_t tick,bool eligible,float threshold=2.f){
  velocity=measured;
  const float speed=length(measured);
  if(!eligible||!finite(measured)||!std::isfinite(speed)||!std::isfinite(threshold)||threshold<1.f||threshold>4.f){armed=false;return false;}
  if(speed<=threshold*.45f){armed=true;return false;}
  if(!armed||speed<threshold||(lastPunch&&(tick<lastPunch||tick-lastPunch<350)))return false;
  armed=false;lastPunch=tick;return true;
 }
};
}
