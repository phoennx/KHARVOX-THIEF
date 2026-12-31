#pragma once
#include "motion_mapping.hpp"
#include "gameplay_context.hpp"
#include "common/pose.hpp"
#include "native_identity.hpp"

namespace thief {
constexpr bool shoulderGrabContext(std::string_view state){
 return state==".?AVMove@Player@@"||state==".?AVGunMove@Player@@"||
        state==".?AVCrouch@Player@@"||state==".?AVCover@Player@@";
}
// Shoulder recognition shared by draw/holster and optional manual reload.
// OpenXR metres, +X right, -Z forward. Pitch/roll cannot move a shoulder
// through the face. Head yaw follows physical turning, never artificial yaw.
inline bool nearTrackingShoulder(const XrPosef& head,const XrVector3f& hand,unsigned side,bool wideLeft=false,bool leftHanded=false){
 using namespace circlevr;
 const Quat q{head.orientation.x,head.orientation.y,head.orientation.z,head.orientation.w};
 const float norm=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
 const Vec3 relative{hand.x-head.position.x,hand.y-head.position.y,hand.z-head.position.z};
 if(side>1||!std::isfinite(norm)||std::abs(norm-1)>.02f||!std::isfinite(length(relative)))return false;
 auto forward=rotate(q,{0,0,-1});forward.y=0;
 if(length(forward)<.2f)return false;
 forward=normalize(forward);const auto right=cross(forward,{0,1,0});
 const float x=dot(relative,right)*(side?1.f:-1.f),y=relative.y,z=-dot(relative,forward);
 if(x<.08f)return false; // never accept the opposite shoulder or face centre
 // A right-hand reload near the cheek must stay outside the holster volume.
 // Require a fresh squeeze behind the head plane for the right shoulder.
 const bool holster=side==(leftHanded?0u:1u);
 if(holster||wideLeft){
  if(z<(holster?.06f:-.16f))return false;
  const float dx=(x-.22f)/.32f,dy=(y+.12f)/.36f,dz=(z-.12f)/.36f;
  return dx*dx+dy*dy+dz*dz<=1.f;
 }
 const float dx=(x-.20f)/.22f,dy=(y+.20f)/.24f,dz=(z-.08f)/.24f;
 return dx*dx+dy*dy+dz*dz<=1.f;
}
inline bool nearWeaponSideHolster(const XrPosef& head,const XrVector3f& hand,bool leftHanded,bool sameSide=false){
 using namespace circlevr;
 const Quat q{head.orientation.x,head.orientation.y,head.orientation.z,head.orientation.w};
 const float norm=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
 const Vec3 delta{hand.x-head.position.x,hand.y-head.position.y,hand.z-head.position.z};
 if(!std::isfinite(norm)||std::abs(norm-1)>.02f||!std::isfinite(length(delta)))return false;
 auto forward=rotate(q,{0,0,-1});forward.y=0;
 if(length(forward)<.2f)return false;
 forward=normalize(forward);
 const auto right=cross(forward,{0,1,0});
 const float side=dot(delta,right)*(leftHanded!=sameSide?1.f:-1.f);
 if(side<.055f||delta.y>-.22f||delta.y<-.72f)return false;
 // A same-side holster sits on the hip instead of reaching across the belly,
 // so waist-height grips in front of the weapon hand keep their interaction.
 const float x=(side-.22f)/.26f,y=(delta.y+.45f)/.26f,z=sameSide?dot(delta,forward)/.25f:(dot(delta,forward)-.13f)/.36f;
 return x*x+y*y+z*z<=1.f;
}
// Where an empty weapon hand reaches with hold-grip weapons. Nothing else uses
// that grip near the body, so both holsters are larger than the shared volumes
// above: the hip goes down to a hanging hand and behind the eyes, which lean
// forward when the player looks down. In the overlap the nearer holster wins.
struct HolsterReach {bool hip{},shoulder{},preferHip{},deep{};bool any()const{return hip||shoulder;}};
inline HolsterReach openHandHolster(const XrPosef& head,const XrVector3f& hand,bool leftHanded,bool splitHolsters,bool sameSide){
 using namespace circlevr;
 HolsterReach result;
 const Quat q{head.orientation.x,head.orientation.y,head.orientation.z,head.orientation.w};
 const float norm=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
 const Vec3 delta{hand.x-head.position.x,hand.y-head.position.y,hand.z-head.position.z};
 if(!std::isfinite(norm)||std::abs(norm-1)>.02f||!std::isfinite(length(delta)))return result;
 auto forward=rotate(q,{0,0,-1});forward.y=0;
 if(length(forward)<.2f)return result;
 forward=normalize(forward);
 const float side=dot(delta,cross(forward,{0,1,0}))*(leftHanded?-1.f:1.f),ahead=dot(delta,forward);
 float shoulder=2,hip=2;
 // Well behind the head the hand may reach toward the spine.
 if(ahead<=.02f&&side>=(ahead<-.1f?-.05f:.06f))
  shoulder=length(Vec3{(side-.20f)/.36f,(delta.y+.10f)/.42f,(ahead+.12f)/.42f});
 const float hipSide=sameSide?side:-side;
 if(splitHolsters&&hipSide>=.02f&&delta.y<=-.22f)
  hip=length(Vec3{(hipSide-.22f)/.30f,(delta.y+.58f)/.36f,(ahead-(sameSide?-.05f:.13f))/(sameSide?.34f:.36f)});
 result.shoulder=shoulder<=1||nearTrackingShoulder(head,hand,leftHanded?0:1,false,leftHanded);
 result.hip=hip<=1||(splitHolsters&&nearWeaponSideHolster(head,hand,leftHanded,sameSide));
 result.preferHip=result.hip&&(!result.shoulder||hip<shoulder);
 result.deep=std::min(hip,shoulder)<=.8f;
 return result;
}
class ShoulderGrabs {
 NativeInputIdentity owner;uint64_t session{},epoch{};
 std::array<bool,2> ready{},old{},reserved{};
 uint64_t reachUntil{};
public:
 // An empty hand often closes just before it arrives at the holster.
 static constexpr uint64_t earlyGripMs=400;
 // overlap: the hand is in both holsters, so either gun is a fair answer.
 struct Result {unsigned pressed{};std::array<bool,2> consumed{};bool hip{},overlap{};};
 Result update(const hands::Snapshot& s,const MappedMotion& mapped,NativeInputIdentity identity,bool eligible,uint64_t now,bool manualLeft=false,bool leftHanded=false,bool splitHolsters=false,bool sameSideHip=false,bool openHand=false,bool aimedAtGun=false){
  if(owner!=identity||session!=s.session||epoch!=s.bindingsEpoch){
   *this={};owner=identity;session=s.session;epoch=s.bindingsEpoch;
  }
  if(!eligible||!s.focused||!s.tick||now<s.tick||now-s.tick>100||!s.headTracked){ready=old=reserved={};reachUntil=0;return {};}
  Result result;
  for(unsigned h=0;h<2;++h){
   if(!mapped.handsReady[h]||!s.hands[h].tracked){ready[h]=old[h]=reserved[h]=false;if(h)reachUntil=0;continue;}
   const bool down=mapped.grips[h];
   if(!down){ready[h]=true;reserved[h]=false;}
   if(h&&(!down||!openHand||now>reachUntil))reachUntil=0;
   const bool fresh=ready[h]&&down&&!old[h],arriving=h&&reachUntil;
   if(fresh||arriving){
    ready[h]=false;
    // Firing wins. Both-grip strikes win except at the explicit manual-ammo
    // shoulder. A rejected grip needs release; a held grip cannot trigger a swap.
    const auto reach=h==1&&openHand?openHandHolster(s.head,s.hands[h].grip.position,leftHanded,splitHolsters,sameSideHip):HolsterReach{};
    // A hand that also points at a loose gun means the holster only when well
    // inside it; at its edge the original volumes decide.
    const bool open=h==1&&openHand&&(!aimedAtGun||reach.deep);
    const bool shoulder=open?reach.shoulder&&!reach.preferHip:nearTrackingShoulder(s.head,s.hands[h].grip.position,leftHanded?1-h:h,manualLeft,leftHanded);
    // A same-side hip touches the shoulder zone; the long gun keeps the overlap.
    const bool hip=open?reach.preferHip:h==1&&splitHolsters&&!(sameSideHip&&shoulder)&&nearWeaponSideHolster(s.head,s.hands[h].grip.position,leftHanded,sameSideHip);
    if((!mapped.grips[1-h]||(h==0&&manualLeft))&&s.hands[0].trigger<.1f&&s.hands[1].trigger<.1f&&
       !s.hands[h].lower&&!s.hands[h].upper&&!s.hands[h].click&&!s.hands[h].menu&&
       !mapped.dpadLayer){
     // A hand still on its way must be well inside: it may cross the edge of
     // one holster to reach the other.
     if((hip||shoulder)&&(fresh||reach.deep)){
      result.pressed|=1u<<h;
      if(h==1){result.hip=hip;result.overlap=reach.hip&&reach.shoulder;reachUntil=0;}
      reserved[h]=h==1; // The manual-reload owner reserves left only on pickup.
     }else if(fresh&&open)reachUntil=now+earlyGripMs;
    }else if(h)reachUntil=0;
   }
   old[h]=down;result.consumed[h]=reserved[h];
  }
  return result;
 }
};
}
