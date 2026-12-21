#pragma once
#include "climb_input.hpp"
#include "motion_mapping.hpp"
#include <atomic>

namespace thief {
// Reserve rope deployment while the right hand retains an equipped firearm.
// A missed left-trigger rack must not become LB, including on grip release.
// This is only a button filter; tracking/trigger input still reaches cocking.
struct WeaponRopeInput {
 NativeObjectIdentity owner;uint64_t session{},epoch{};bool releaseLeft{};
 bool update(bool enabled,bool weaponHeld,NativeObjectIdentity actor,
             const hands::Snapshot& sample,const MotionMappingOptions& options,uint64_t now){
  if(owner!=actor||session!=sample.session||epoch!=sample.bindingsEpoch){
   *this={};owner=actor;session=sample.session;epoch=sample.bindingsEpoch;
  }
  if(!enabled||!actor.valid()||!sample.focused||!sample.tick||now<sample.tick||now-sample.tick>100){*this={};return false;}
  const auto& right=sample.hands[1];const auto& left=sample.hands[0];
  const float pressure=right.profile==hands::Profile::Index?right.squeezeForce:right.squeeze;
  const float threshold=(right.profile==hands::Profile::Index?options.indexForce:options.gripPress)*.65f;
  const bool held=weaponHeld&&right.tracked&&std::isfinite(pressure)&&pressure>=threshold;
  // Tracking loss is not a physical release. Keep the consumed trigger tail
  // until a fresh tracked neutral sample, including a weapon swap/holster.
  if(left.tracked&&std::isfinite(left.trigger)&&left.trigger<.1f)releaseLeft=false;
  else if(held)releaseLeft=true;
  return held||releaseLeft;
 }
 static void filter(XINPUT_GAMEPAD& pad,bool blocked){if(blocked)pad.wButtons&=~XINPUT_GAMEPAD_LEFT_SHOULDER;}
};
// FastGrappleController::IsAttached (d6c850) admits phases4/5/11, a live
// generation-qualified target and no detach flag. Only ground states use the
// pull modifier; hanging ropes retain the separate climb/swing policy.
inline bool groundRopePullContext(std::string_view state,unsigned phase,bool detached,bool targetValid){
 const bool ground=state==".?AVMove@Player@@"||state==".?AVGunMove@Player@@"||
  state==".?AVGunMoveGrapple@Player@@"||state==".?AVCrouch@Player@@"||state==".?AVDragRope@Player@@";
 return ground&&!detached&&targetValid&&(phase==4||phase==5||phase==11);
}
// The rope motor consumes the joypad's native WORLD direction, not the XR
// stick. Project view-relative swing into the authored camera frame once at
// the fresh input boundary, then let native code populate all direction caches.
inline bool ropeSwingAxes(float x,float y,circlevr::Quat view,circlevr::Quat nativeCamera,
                          float (&axes)[2],circlevr::Vec3& requested){
 auto valid=[](circlevr::Quat q){const float n=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;return std::isfinite(n)&&std::abs(n-1.f)<.02f;};
 if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>1.01f||std::abs(y)>1.01f||!valid(view)||!valid(nativeCamera))return false;
 const float magnitude=std::hypot(x,y);
 if(magnitude<.0001f){axes[0]=axes[1]=0;requested={};return true;}
 const auto f=circlevr::rotate(view,{0,0,1});const float planar=std::hypot(f.x,f.z);
 if(!std::isfinite(planar)||planar<.01f)return false;
 // Forward=-Y and right=-X in the game's stick convention. Head pitch/roll
 // cannot turn a swing into climbing or reduce its analog strength.
 requested={(-f.z*x-f.x*y)/(planar*magnitude),0,(f.x*x-f.z*y)/(planar*magnitude)};
 ClimbInputProjection projection;
 return projection.map(requested,nativeCamera,std::min(magnitude,1.f),axes);
}
// Native throw (phase 2) holds the hook until the arm animation signals the
// release. Raising that signal on the first phase-2 update throws at once, as
// native does from LedgeDrop. The animation still sends its own signal later:
// outside a throw it could start a second one, so that single one is dropped.
struct RopeInstantRelease {
 static constexpr uint64_t lateSignalMs=1500;
 uintptr_t controller{};uint64_t until{};
 void released(uintptr_t c,uint64_t now){controller=c;until=now+lateSignalMs;}
 bool dropSignal(uintptr_t c,unsigned phase,uint64_t now){
  if(!c||c!=controller)return false;
  if(now>=until){controller=0;return false;}
  if(phase==2)return false; // a new throw: its own release
  controller=0;return true;
 }
};
// Grip rope: the left (off-hand, hand 0) grip throws the rope and holds it.
// On an attached rope the held grip swings with the stick; the left trigger
// as well turns the stick into up/down climbing. Letting go of the grip on a
// free-hanging rope jumps forward, along the view. Only a real release
// counts: focus, tracking, actor, session or profile loss, or the grip moving
// onto a weapon, clears the hold without jumping. A release without recent
// swing speed (just caught, hanging still) keeps the player on the rope.
enum class GripRopeMode:uint8_t{None,Swing,Climb};
inline float ropeGripValue(const hands::Hand& hand){return hand.profile==hands::Profile::Index?hand.squeezeForce:hand.squeeze;}
inline float ropeGripPress(const hands::Hand& hand,const MotionMappingOptions& o){return hand.profile==hands::Profile::Index?o.indexForce:o.gripPress;}
struct GripRopeInput {
 // aim: the weapon-hand grip asks for the native rope aim (sidearm). With a
 // gun in that hand the held grip aims as soon as the rope is caught. Without
 // one, a grip already held keeps the swing until it is squeezed again or the
 // trigger is pulled. Climbing (grip and left trigger) goes first.
 struct Result {GripRopeMode mode{};bool jump{},aim{};};
 static constexpr uint64_t minimumHoldMs=150,jumpPulseMs=120,momentumMemoryMs=1500,speedWindowMs=50,aimExitMs=100;
 NativeObjectIdentity owner;uint64_t session{},epoch{};
 bool held{},climb{},aim{},aimArmed{},positionValid{};
 uint64_t heldSince{},jumpUntil{},fastUntil{},positionTick{};
 circlevr::Vec3 position{};
 bool jumping(uint64_t now)const{return jumpUntil&&now<jumpUntil;}
 // freeRope: a free-hanging rope, including the native aim entered from it.
 // weaponGrip: the left grip holds a firearm (support grab); it has priority.
 // gunInHand: the firearm is really in the weapon hand, not holstered.
 // view: the first-person eye in metres; it moves with the swing.
 Result update(bool enabled,bool freeRope,NativeObjectIdentity actor,const hands::Snapshot& sample,
               const MotionMappingOptions& options,bool weaponGrip,bool viewValid,circlevr::Vec3 view,float minimumSpeed,uint64_t now,bool gunInHand=false){
  if(owner!=actor||session!=sample.session||epoch!=sample.bindingsEpoch){
   *this={};owner=actor;session=sample.session;epoch=sample.bindingsEpoch;
  }
  const bool fresh=sample.focused&&sample.tick&&now>=sample.tick&&now-sample.tick<=100;
  if(!enabled||!actor.valid()||!fresh){const auto keep=owner;const auto s=session,e=epoch;*this={};owner=keep;session=s;epoch=e;return {};}
  // Weapon hand (hand 1): a held grip aims the sidearm from the rope.
  const auto& weaponHand=sample.hands[1];const float weaponSqueeze=ropeGripValue(weaponHand);
  if(weaponHand.tracked&&std::isfinite(weaponSqueeze)){
   const float weaponPress=ropeGripPress(weaponHand,options);
   if(gunInHand||weaponSqueeze<weaponPress*.65f||(std::isfinite(weaponHand.trigger)&&weaponHand.trigger>=.25f))aimArmed=true;
   aim=aimArmed&&weaponSqueeze>=(aim?weaponPress*.65f:weaponPress);
  }else aim=false;
  if(jumpUntil){
   // The pulse ends early once the native jump has left the rope state.
   if(now<jumpUntil&&freeRope)return {GripRopeMode::Swing,true,false};
   jumpUntil=0;
  }
  if(viewValid&&std::isfinite(view.x)&&std::isfinite(view.y)&&std::isfinite(view.z)){
   if(!positionValid){position=view;positionTick=now;positionValid=true;}
   else if(now-positionTick>=speedWindowMs){
    const float dt=float(now-positionTick)*.001f;
    const float speed=std::hypot(view.x-position.x,view.z-position.z)/dt;
    if(std::isfinite(speed)&&speed>=minimumSpeed)fastUntil=now+momentumMemoryMs;
    position=view;positionTick=now;
   }
  }else positionValid=false;
  const auto& hand=sample.hands[0];
  const float squeeze=ropeGripValue(hand),press=ropeGripPress(hand,options);
  if(!hand.tracked||!std::isfinite(hand.trigger)||!std::isfinite(squeeze)||weaponGrip){held=climb=false;return {GripRopeMode::None,false,aim};}
  const bool pressed=squeeze>=(held?press*.65f:press);
  climb=hand.trigger>=(climb?.35f:.55f);
  if(pressed){
   if(!held)heldSince=now;
   held=true;
   return {climb?GripRopeMode::Climb:GripRopeMode::Swing,false,aim&&!climb};
  }
  climb=false;
  if(held){
   held=false;
   if(freeRope&&now-heldSince>=minimumHoldMs&&now<fastUntil){
    // The native aim has to end before the rope accepts a jump.
    jumpUntil=now+jumpPulseMs+(aim?aimExitMs:0);
    return {GripRopeMode::Swing,true,false};
   }
  }
  return {GripRopeMode::None,false,aim};
 }
};
// Off the rope, a fresh left-grip press throws the rope: native LB, held for
// as long as the grip is. A weapon in hand has priority: wait briefly for the
// support grab to latch onto it. A latched weapon grip never throws, and
// reaching the weapon with a held grip releases the rope button, unless the
// native throw has begun: that press then belongs to the rope until released.
// So does any grip held on a rope: the hand cannot support a weapon there. A
// grip held into this context (e.g. after leaving a rope) needs a new press.
struct GripRopeThrow {
 static constexpr uint64_t weaponDecisionMs=80,nativeStartMs=120;
 NativeObjectIdentity owner;uint64_t session{},epoch{},since{},issuedAt{};
 bool down{},armed{},pending{},rope{},issued{},owned{};
 bool update(bool enabled,NativeObjectIdentity actor,const hands::Snapshot& sample,const MotionMappingOptions& options,
             bool firearm,bool weaponGrip,uint64_t now,bool nativeThrow=false,bool onRope=false){
  if(owner!=actor||session!=sample.session||epoch!=sample.bindingsEpoch){
   *this={};owner=actor;session=sample.session;epoch=sample.bindingsEpoch;
  }
  const auto& hand=sample.hands[0];const float squeeze=ropeGripValue(hand),press=ropeGripPress(hand,options);
  const bool fresh=sample.focused&&sample.tick&&now>=sample.tick&&now-sample.tick<=100;
  if(!actor.valid()||!fresh||!hand.tracked||!std::isfinite(squeeze)){down=armed=pending=rope=issued=owned=false;return false;}
  down=squeeze>=(down?press*.65f:press);
  if(!down){armed=true;pending=rope=issued=owned=false;return false;}
  if(onRope||(issued&&nativeThrow))owned=true;
  if(!enabled){armed=pending=rope=false;return false;}
  if(armed){armed=false;since=now;pending=firearm;if(!firearm)issue(now);}
  if(pending){
   if(weaponGrip)pending=false;
   else if(now-since>=weaponDecisionMs){pending=false;issue(now);}
  }
  // The support grab can latch just as the throw starts: leave the native
  // side time to report it before giving the grip back to the weapon.
  if(weaponGrip&&!owned&&now-issuedAt>=nativeStartMs)rope=issued=false;
  return rope;
 }
 void issue(uint64_t now){rope=issued=true;issuedAt=now;}
};
// Input thread to arm IK: the rope owns the left grip, so it is neither a
// two-hand weapon hold nor the native aim that hold requests. Expires when the
// gameplay input stops.
inline std::atomic<uint64_t> ropeGripOwnedTick{};
inline bool ropeOwnsLeftGrip(uint64_t now){const auto t=ropeGripOwnedTick.load(std::memory_order_relaxed);return t&&(now<t||now-t<=250);}
// Reuse the mapper's Quest/Index thresholds, hysteresis and release gates.
// Publish only the owned attachment's held swing modifier; no virtual key
// remains latched after focus, tracking, actor or routing changes. With the
// grip rope, the left grip selects swing and the left trigger climbing.
struct RopeSwingInput {
 uintptr_t owner{};uint32_t generation{};uint64_t tick{},session{},epoch{};
 bool grips[2]{},aim{};GripRopeMode trigger{};
 void update(bool enabled,std::string_view state,uintptr_t actor,uint32_t gen,
             const hands::Snapshot& sample,const MappedMotion& mapped,
             const MotionMappingOptions& options,XINPUT_GAMEPAD& pad,uint64_t now,
             bool gripRope=false,GripRopeMode mode=GripRopeMode::None,bool aimRequest=false){
  *this={};
  if(!enabled||!attachedRope(state)||!actor||!mapped.valid||mapped.dpadLayer||
     !sample.focused||!sample.tick||now<sample.tick||now-sample.tick>100)return;
  for(unsigned h=0;h<2;++h){
   grips[h]=sample.hands[h].tracked&&mapped.handsReady[h]&&mapped.grips[h];
   if(grips[h])pad.wButtons&=~(h?options.rightGrip:options.leftGrip);
  }
  if(gripRope){grips[0]=grips[1]=false;trigger=mode;aim=aimRequest;if(mode==GripRopeMode::None&&!aim)return;}
  else if(!grips[0]&&!grips[1])return;
  owner=actor;generation=gen;tick=sample.tick;session=sample.session;epoch=sample.bindingsEpoch;
 }
 bool current(uintptr_t actor,uint32_t gen,const hands::Snapshot& sample,uint64_t now)const{
  return owner==actor&&generation==gen&&tick&&now>=tick&&now-tick<=100&&
   sample.focused&&sample.tick&&now>=sample.tick&&now-sample.tick<=100&&
   sample.session==session&&sample.bindingsEpoch==epoch;
 }
 bool active(uintptr_t actor,uint32_t gen,const hands::Snapshot& sample,uint64_t now)const{
  if(!current(actor,gen,sample,now))return false;
  if(trigger!=GripRopeMode::None)return trigger==GripRopeMode::Swing&&sample.hands[0].tracked;
  return (grips[0]&&sample.hands[0].tracked)||(grips[1]&&sample.hands[1].tracked);
 }
 // Weapon-hand grip held on the rope: native aim owns LT, never the climb.
 bool aiming(uintptr_t actor,uint32_t gen,const hands::Snapshot& sample,uint64_t now)const{
  return current(actor,gen,sample,now)&&aim&&sample.hands[1].tracked;
 }
 // Grip and trigger held: the native rope-climb modifier, stick climbs.
 bool climbing(uintptr_t actor,uint32_t gen,const hands::Snapshot& sample,uint64_t now)const{
  return current(actor,gen,sample,now)&&trigger==GripRopeMode::Climb&&sample.hands[0].tracked;
 }
};
// Ground pull uses the same freshness/owner guards, but has a separately
// validated tether and never enables the suspended-rope swing action.
struct GroundRopePullInput {
 RopeSwingInput held;
 void update(bool enabled,uintptr_t actor,uint32_t generation,const hands::Snapshot& sample,const MappedMotion& mapped){
  held={};
  if(enabled&&mapped.valid&&mapped.ropePull)
   held={actor,generation,sample.tick,sample.session,sample.bindingsEpoch,{mapped.grips[0],mapped.grips[1]}};
 }
 bool active(uintptr_t actor,uint32_t generation,const hands::Snapshot& sample,uint64_t now)const{
  return held.active(actor,generation,sample,now);
 }
};
// An explicit swing request must also suppress native LT/LB's rope-climb
// result, otherwise OR-ing the shortcut still prevents fore/aft swinging.
inline bool ropeClimbAction(bool native,std::string_view state,float x,float y,bool swing){
 return attachedRope(state)?(!swing&&(native||ropeClimbInput(state,x,y))):native;
}
}
