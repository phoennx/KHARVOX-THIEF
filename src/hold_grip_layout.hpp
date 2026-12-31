#pragma once
#include "controller_tracking.hpp"
#include <cmath>
#include <cstdint>

namespace thief {
// Optional "hold grip to keep weapon" layout for on-foot routes. Role order
// follows the mapper (after Left Hand Mode): hands[1] is the weapon/turn hand.
// Right stick up/down become the jump (B) and crouch (A) buttons; the physical
// B reloads and A requests focus. Turning keeps the stick's horizontal axis.
// Without a gun to reload B does nothing: only the stick jumps, as the button
// prompts show.
struct HoldGripButtons {bool reload{},focus{};};
class HoldGripLayout {
 bool stickArmed{},up{},down{},reloadArmed{},focusArmed{},faceHeld{},faceReload{};
public:
 HoldGripButtons apply(hands::Snapshot& s,bool eligible,bool canReload){
  auto& h=s.hands[1];
  if(!eligible||!h.tracked||!std::isfinite(h.stick.x)||!std::isfinite(h.stick.y)){*this={};return {};}
  HoldGripButtons result;
  if(!h.upper)reloadArmed=true;
  if(!h.lower)focusArmed=true;
  // The press decides: a B held before the gun is in hand never reloads it.
  if(!h.upper)faceHeld=faceReload=false;
  else if(reloadArmed&&!faceHeld){faceHeld=true;faceReload=canReload;}
  result.reload=faceReload;
  result.focus=focusArmed&&h.lower;
  // The support-hand D-pad layer and the grenade click keep the raw stick.
  if(s.hands[0].upper||h.click){stickArmed=up=down=false;h.upper=h.lower=false;return result;}
  const float x=h.stick.x,y=h.stick.y;
  // A fresh neutral is required, so a turn sweeping upward never jumps.
  if(std::hypot(x,y)<.25f){stickArmed=true;up=down=false;}
  else if(up){if(y<.35f||std::abs(x)>.65f)up=false;}
  else if(down){if(y>-.35f||std::abs(x)>.65f)down=false;}
  else if(stickArmed&&std::abs(x)<.45f){
   if(y>.65f){up=true;stickArmed=false;}
   else if(y<-.65f){down=true;stickArmed=false;}
  }
  h.upper=up;h.lower=down;h.lowerActive=true;
  h.stick.y=0;if(up||down)h.stick.x=0;
  return result;
 }
};
// Holster once the weapon-hand grip has stayed released briefly. A tracking
// or input gap is not a release; the caller passes eligible=false then.
// One request per release: a refused holster is not retried every frame.
class GripReleaseHolster {
 uint64_t releasedSince{};bool requested{};
public:
 // Short: the put-away itself is instant, so this is the whole felt delay.
 static constexpr uint64_t releaseMs=60;
 bool update(bool eligible,bool held,uint64_t now){
  if(!eligible||held){releasedSince=0;requested=false;return false;}
  if(requested)return false;
  if(!releasedSince||now<releasedSince)releasedSince=now;
  if(now-releasedSince<releaseMs)return false;
  requested=true;return true;
 }
};
}
