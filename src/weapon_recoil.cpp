#include "weapon_recoil.hpp"
#include "scene_state.hpp"
#include "alpha_settings.hpp"
#include <safetyhook.hpp>
#include <cstring>
#include <mutex>

namespace thief { namespace {
// PlayerAimRecoil runs each weapon's authored recoil (spring or linear engine)
// after every shot. Its camera instance only turns the native aim camera, which
// the headset replaces. Read the result; leave the simulation untouched.
struct Sample {uintptr_t player{},recoil{};RecoilAngles angles{};uint64_t tick{};};
std::mutex mutex;Sample latest;
safetyhook::InlineHook* updateHook{};
uintptr_t base(){return reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));}
uintptr_t table(){return base()+gameRva(0x28bda00,0x2a0aaa0);}
void update(uintptr_t recoil,uintptr_t player,uint64_t aimDelta){
 updateHook->call<void>(recoil,player,aimDelta);
 uintptr_t vt{};int kind{};
 // Kind 1 is the reticle's own bounce on the flat HUD.
 if(!player||!readField(recoil,vt)||vt!=table()||!readField(recoil+0x24,kind)||kind!=0)return;
 using Angle=float(*)(uintptr_t);
 const auto slots=reinterpret_cast<const Angle*>(vt);
 const RecoilAngles angles{slots[3](recoil),slots[4](recoil)};
 // A second aiming machine updates its own idle instance every frame.
 std::lock_guard lock(mutex);
 if(angles.yaw||angles.pitch||recoil==latest.recoil)latest={player,recoil,angles,GetTickCount64()};
}
}
RecoilAngles nativeWeaponRecoil(uintptr_t player){
 std::lock_guard lock(mutex);
 return latest.player==player&&GetTickCount64()-latest.tick<=100?latest.angles:RecoilAngles{};
}
void installWeaponRecoil(){
 if(alphaSettings().weaponRecoil<=0)return;
 const auto entry=base()+gameRva(0xc2cde0,0xcad3f0);
 constexpr unsigned char expected[]{0x40,0x53,0x56,0x57,0x41,0x55,0x48,0x83,0xec,0x78,0xc5,0xf8,0x29,0x74,0x24,0x60};
 unsigned char bytes[sizeof(expected)]{};uintptr_t slot{};
 if(!readMemory(entry,bytes,sizeof(bytes))||memcmp(bytes,expected,sizeof(bytes))||!readField(table(),slot)||slot!=entry){
  logf("ALPHA weapon recoil refused: PlayerAimRecoil signature mismatch");return;
 }
 updateHook=new safetyhook::InlineHook(safetyhook::create_inline(reinterpret_cast<void*>(entry),reinterpret_cast<void*>(update),safetyhook::InlineHook::StartDisabled));
 const bool ok=*updateHook&&bool(updateHook->enable());
 logf("ALPHA weapon recoil installed=%d strength=%.2f; native per-weapon camera recoil moves the tracked barrel",ok,alphaSettings().weaponRecoil);
}
}
