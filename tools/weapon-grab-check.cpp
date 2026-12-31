#include "weapon_grab_policy.hpp"
#include <cstdio>
#include <limits>
#include <stdexcept>
using namespace thief;using circlevr::Vec3;
void check(bool value,const char* why){if(!value)throw std::runtime_error(why);}
int main(){try{
 // Standing player: eyes at 1.7 m, hand forward and down, controller aimed level.
 WeaponGrabView v;v.eye.position={0,1.7f,0};v.hand.position={0,1.3f,.4f};
 const auto score=[&](Vec3 at,bool current=false){return weaponGrabScore(v,at,current);};
 check(score({0,0,1.7f})>=0,"hand covers a gun on the floor");
 check(score({0,1.3f,2.2f})>=0,"controller points at a gun");
 check(score({0,1.3f,3.3f})>=0,"reaches almost three metres");
 check(score({0,1.3f,3.6f})<0,"beyond reach");
 check(score({.7f,1.3f,2.2f})>=0,"pointing roughly at a gun is enough");
 check(score({1.5f,0,1.7f})<0,"gun beside the hand");
 check(score({0,1.3f,-2})<0,"gun behind the player");
 check(score({0,1.1f,.4f})>=0,"touching the gun");
 check(score({0,1.3f,1.5f})<score({.25f,1.3f,1.5f}),"best aligned gun wins");
 check(score({0,1.3f,1.7f})<score({0,0,1.7f}),"a pointed gun beats a covered one");
 check(score({0,1.3f,2.2f})<score({.3f,1.3f,1.7f})&&score({.3f,1.3f,1.7f})>0,"direction beats distance");
 check(circlevr::length(weaponGrabCurve({1,0,0},{5,5,5},{0,2,0},0)-Vec3{1,0,0})+circlevr::length(weaponGrabCurve({1,0,0},{5,5,5},{0,2,0},1)-Vec3{0,2,0})<.001f,"curve joins hand and gun");
 const Vec3 edge{1.f,1.3f,2.2f};
 check(score(edge)<0&&score(edge,true)>=0,"the current target is sticky");
 check(score({std::numeric_limits<float>::quiet_NaN(),0,1})<0,"invalid position");
 auto big=v;big.scale=2;big.eye.position=v.eye.position*2;big.hand.position=v.hand.position*2;
 check(std::abs(weaponGrabScore(big,{0,0,3.4f},false)-score({0,0,1.7f}))<.001f,"world scale");
 const circlevr::Pose from{circlevr::Quat::fromAxisAngle({0,1,0},1),{0,0,2}};auto hand=v.hand;hand.orientation={0,0,0,-1};
 check(circlevr::length(weaponGrabFlight(from,hand,0).position-from.position)<.001f,"flight starts where the gun lay");
 const auto end=weaponGrabFlight(from,hand,1);
 check(circlevr::length(end.position-hand.position)<.001f&&std::abs(end.orientation.w)>.999f,"flight ends in the hand");
 const auto mid=weaponGrabFlight(from,hand,.5f).orientation;
 check(std::abs(mid.x*mid.x+mid.y*mid.y+mid.z*mid.z+mid.w*mid.w-1)<.001f&&std::abs(mid.w)>.87f,"shortest turn");
 WeaponGrabPress p;
 check(!p.update(true,false,true).pressed,"open hand");
 auto r=p.update(true,true,true);check(r.pressed&&r.consumed,"squeeze over a gun");
 r=p.update(false,true,false);check(!r.pressed&&r.consumed,"the whole squeeze stays reserved");
 r=p.update(true,true,true);check(!r.pressed,"one gun per squeeze");
 check(!p.update(true,false,false).consumed,"release frees the grip");
 r=p.update(true,true,false);check(!r.pressed&&!r.consumed,"no gun: native grip action");
 check(!p.update(true,true,true).pressed,"sweeping a closed hand over a gun does nothing");
 p.update(false,false,true);check(!p.update(true,true,true).pressed,"squeeze must start on an empty hand");
 puts("weapon grab check passed");return 0;
}catch(const std::exception& e){fprintf(stderr,"FAILED: %s\n",e.what());return 1;}}
