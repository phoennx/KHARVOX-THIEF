#include "weapon_recoil.hpp"
#include <cstdio>
#include <cstdlib>
using namespace thief;using namespace circlevr;
static void check(bool ok,const char* what){if(!ok){printf("FAIL %s\n",what);exit(1);}}
static bool near(float a,float b,float e=.001f){return std::fabs(a-b)<e;}
int main(){
 RecoilKick kick;
 auto k=kick.update({1,3},.01f);check(near(k.yaw,1)&&near(k.pitch,3),"native recoil passes through unchanged");
 k=kick.update({.5f,2},.01f);check(near(k.yaw,.5f)&&near(k.pitch,2),"native recovery passes through unchanged");
 k=kick.update({},.01f);check(near(k.pitch,2),"a dropped remainder does not snap");
 k=kick.update({},.08f);check(near(k.pitch,2*std::exp(-1.f)),"it eases out");
 k=kick.update({0,1},.01f);check(k.pitch>1&&k.pitch<2,"a new shot adds to what is left");
 for(int i=0;i<200;++i)k=kick.update({},.011f);
 check(near(k.yaw,0)&&near(k.pitch,0),"the gun returns to the hand");
 k=kick.update({NAN,1},.01f);check(std::isfinite(k.yaw)&&std::isfinite(k.pitch),"invalid native values are ignored");
 // Barrel forward +Z, up +Y, right -X; the wrist carries an arbitrary binding.
 const auto bind=Quat::fromAxisAngle(normalize(Vec3{1,2,3}),.7f);
 const auto barrel=[&](Quat muzzle,RecoilAngles a){
  const auto wrist=recoilWrist(muzzle*conjugate(bind),muzzle,a);return rotate(wrist*bind,{0,0,1});};
 auto f=barrel({},{0,10});check(near(f.y,std::sin(10*.01745329f))&&near(f.x,0),"pitch lifts the barrel");
 f=barrel({},{10,0});check(near(f.x,-std::sin(10*.01745329f))&&near(f.y,0),"yaw turns it right");
 f=barrel(Quat::fromAxisAngle({0,0,1},1.5707963f),{0,10});check(near(f.y,0)&&std::fabs(f.x)>.1f,"a gun held sideways kicks sideways");
 puts("weapon recoil check passed");
}
