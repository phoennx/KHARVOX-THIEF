// Motion blur off in VR. The native post chain runs motion-blur-new.cpp at
// output resolution for every eye even when the user setting MotionBlur is 0
// (about 0.3 ms per eye on the GPU). Frame setup already clears FrameParams'
// motion blur flag in some cases; this clears it after those native writes,
// so RenderPost configures its whole chain without motion blur. Skipping only
// the RenderPost call instead leaves the next pass reading an empty target.
// THIEF_NATIVE_MOTION_BLUR=1 keeps the game's motion blur.
#include "vr_motion_blur.hpp"
#include "scene_state.hpp"
#include <safetyhook.hpp>
#include <array>
#include <atomic>
#include <mutex>

void logf(const char* fmt,...);

namespace {
uintptr_t flagOffset{};
std::atomic<uint64_t> cleared{};
void clearMotionBlur(safetyhook::Context& c){
 // R14 is FrameParams throughout this part of the frame setup.
 auto* flag=reinterpret_cast<unsigned char*>(c.r14+flagOffset);
 if(*flag){*flag=0;if(cleared.fetch_add(1,std::memory_order_relaxed)==0)logf("VR motion blur cleared in FrameParams=%p",reinterpret_cast<void*>(c.r14));}
}
}
void installVrMotionBlur(){
 static std::once_flag once;std::call_once(once,[]{
  wchar_t keep[2]{};GetEnvironmentVariableW(L"THIEF_NATIVE_MOTION_BLUR",keep,2);
  if(keep[0]==L'1'){logf("VR motion blur: native motion blur kept (THIEF_NATIVE_MOTION_BLUR=1)");return;}
  const auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
  // The game's own two clears of the flag, then mov rcx,[rip+disp32]; the hook
  // replaces that last instruction (u4 0x14013ff74, tll 0x140149c1a).
  const bool tll=thief::lostLegacy();
  flagOffset=tll?0x109d7:0x10977;
  const std::array<unsigned char,33> expected=tll?
   std::array<unsigned char,33>{0x41,0xc6,0x86,0xd7,0x09,0x01,0x00,0x00,0x41,0x80,0xbe,0xd6,0x09,0x01,0x00,0x00,0x74,0x08,0x41,0xc6,0x86,0xd7,0x09,0x01,0x00,0x00,0x48,0x8b,0x0d,0x5f,0x74,0xe9,0x03}:
   std::array<unsigned char,33>{0x41,0xc6,0x86,0x77,0x09,0x01,0x00,0x00,0x41,0x80,0xbe,0x76,0x09,0x01,0x00,0x00,0x74,0x08,0x41,0xc6,0x86,0x77,0x09,0x01,0x00,0x00,0x48,0x8b,0x0d,0x25,0x63,0xcf,0x03};
  const auto clears=base+thief::gameRva(0x13ff5a,0x149c00);
  std::array<unsigned char,33> actual{};
  if(!thief::readMemory(clears,actual.data(),actual.size())||actual!=expected){logf("VR motion blur: frame setup signature mismatch; native motion blur kept");return;}
  auto* hook=new safetyhook::MidHook(safetyhook::create_mid(reinterpret_cast<void*>(clears+0x1a),clearMotionBlur));
  logf("VR motion blur off installed=%d; THIEF_NATIVE_MOTION_BLUR=1 keeps it",bool(*hook));
 });
}
