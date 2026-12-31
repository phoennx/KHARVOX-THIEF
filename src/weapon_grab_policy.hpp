#pragma once
#include "common/pose.hpp"
#include "native_identity.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace thief {
// Distance grab: hold the empty weapon hand over a weapon lying in the world
// and squeeze the grip. World units are metres times the world scale; native
// poses face +Z.
struct WeaponGrabView {circlevr::Pose eye,hand;float scale{1};};
constexpr float weaponGrabReachMetres=3.f,weaponGrabTouchMetres=.5f;
// Half angles around the controller's direction, and around the hand seen from the eyes.
constexpr float weaponGrabPointDegrees=25.f,weaponGrabCoverDegrees=15.f;
// Lower is better, negative is out of reach. The controller's direction decides;
// a weapon the hand only covers, as seen from the eyes, counts when none is pointed at.
inline float weaponGrabScore(const WeaponGrabView& v,circlevr::Vec3 weapon,bool current){
 using namespace circlevr;
 const auto toWeapon=weapon-v.hand.position,fromEye=weapon-v.eye.position,eyeToHand=v.hand.position-v.eye.position;
 const float distance=length(toWeapon)/v.scale,sight=length(fromEye);
 if(!(distance<=weaponGrabReachMetres)||!(sight>.001f))return -1; // also refuses NaN
 if(distance<=weaponGrabTouchMetres)return distance*.01f;
 const auto seen=fromEye*(1/sight);
 if(dot(rotate(v.eye.orientation,{0,0,1}),seen)<.5f)return -1; // outside a 60 degree gaze cone
 const auto degrees=[](Vec3 a,Vec3 b){return std::acos(std::clamp(dot(a,b),-1.f,1.f))*57.2957795f;};
 const float reach=length(eyeToHand);
 const float covered=reach>.05f*v.scale?degrees(eyeToHand*(1/reach),seen):180.f;
 const float pointed=degrees(rotate(v.hand.orientation,{0,0,1}),normalize(toWeapon));
 // The held target keeps a wider cone, so a trembling hand does not lose it.
 const float slack=current?1.4f:1.f;
 if(pointed<=weaponGrabPointDegrees*slack)return pointed/(weaponGrabPointDegrees*slack)+distance*.02f;
 return covered<=weaponGrabCoverDegrees*slack?2+covered/(weaponGrabCoverDegrees*slack)+distance*.02f:-1;
}
inline float weaponGrabFlightSeconds(float metres){return std::clamp(.08f+.04f*metres,.08f,.22f);}
// Accelerates toward the hand, wherever the hand is now, and turns into it.
inline circlevr::Pose weaponGrabFlight(const circlevr::Pose& from,const circlevr::Pose& hand,float t){
 using namespace circlevr;
 t=std::clamp(t,0.f,1.f);t*=t;
 const auto &a=from.orientation,&b=hand.orientation;
 const float s=a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w<0?-t:t,r=1-t;
 return {normalize(Quat{a.x*r+b.x*s,a.y*r+b.y*s,a.z*r+b.z*s,a.w*r+b.w*s}),from.position+(hand.position-from.position)*t};
}
// The thin curve from the hand to the selected weapon leaves along the pointing
// direction. t runs from the hand (0) to the weapon (1).
inline circlevr::Vec3 weaponGrabCurve(circlevr::Vec3 hand,circlevr::Vec3 bend,circlevr::Vec3 weapon,float t){
 return hand*((1-t)*(1-t))+bend*(2*t*(1-t))+weapon*(t*t);
}
// Hand poses of the last moments, in native world units. A released gun keeps
// the motion the hand had while it still held the gun.
struct ThrowMotion {circlevr::Vec3 velocity{},spin{};};
class ThrowHistory {
 struct Sample {circlevr::Pose hand;uint64_t tick{};};
 Sample samples[16]{};unsigned next{};
public:
 static constexpr uint64_t windowMs=70;
 static constexpr float maxMetresPerSecond=25.f,maxRadiansPerSecond=30.f;
 void add(const circlevr::Pose& hand,uint64_t tick){
  const auto last=samples[(next+15)%16].tick;
  if(tick<last||tick-last>100)*this={};
  else if(tick-last<5)return; // the controller updates more than once per frame
  samples[next]={hand,tick};next=(next+1)%16;
 }
 ThrowMotion release(uint64_t at,float scale)const{
  using namespace circlevr;
  const Sample *first{},*last{};
  for(const auto& s:samples)if(s.tick&&s.tick<=at&&at-s.tick<=windowMs){
   if(!first||s.tick<first->tick)first=&s;
   if(!last||s.tick>last->tick)last=&s;
  }
  if(!first||last->tick-first->tick<15)return {};
  const float seconds=float(last->tick-first->tick)*.001f;
  ThrowMotion m{(last->hand.position-first->hand.position)*(1/seconds),{}};
  auto turn=normalize(last->hand.orientation*conjugate(first->hand.orientation));
  if(turn.w<0)turn={-turn.x,-turn.y,-turn.z,-turn.w};
  const Vec3 axis{turn.x,turn.y,turn.z};const float s=length(axis);
  if(s>1e-4f)m.spin=axis*(2*std::atan2(s,turn.w)/(s*seconds));
  const auto limit=[](Vec3 v,float max){const float n=length(v);return !std::isfinite(n)?Vec3{}:n>max?v*(max/n):v;};
  return {limit(m.velocity,maxMetresPerSecond*scale),limit(m.spin,maxRadiansPerSecond)};
 }
};
// A thrown gun comes back by itself after a while, or at once when the player
// reaches for it at its empty holster. A reach stays valid for a moment, in case
// the game refuses the pickup at first; one made before the throw never counts.
constexpr uint64_t thrownMs=3000,recallMs=1500;
inline bool thrownRecalled(uint64_t now,uint64_t thrownAt,uint64_t reachedAt){
 return reachedAt&&reachedAt>=thrownAt&&now>=reachedAt&&now-reachedAt<=recallMs;
}
inline bool thrownDue(uint64_t now,uint64_t thrownAt,uint64_t reachedAt){
 return now-thrownAt>=thrownMs||thrownRecalled(now,thrownAt,reachedAt);
}
// A picked gun comes loaded. Its own reserve fills the clip first; whatever is
// missing is free, so a gun found with a few rounds is still ready to fire.
struct LoadedClip {short clip{},reserve{};};
inline LoadedClip loadPickedClip(int capacity,short clip,short reserve){
 if(capacity<=0||capacity>=32768||clip<0||reserve<0||clip>=capacity)return {clip,reserve};
 const int missing=capacity-clip;
 return {short(capacity),short(reserve-std::min<int>(reserve,missing))};
}
// One pickup per squeeze. The squeeze must start on an empty hand.
class WeaponGrabPress {
 bool armed{},reserved{};
public:
 struct Result {bool pressed{},consumed{};};
 Result update(bool eligible,bool down,bool target){
  if(!down){armed=eligible;reserved=false;return {};}
  const bool pressed=armed&&eligible&&target;
  armed=false;if(pressed)reserved=true;
  return {pressed,reserved};
 }
};
}
