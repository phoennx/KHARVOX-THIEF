// GPU timestamps at the edges of the native RenderPost, written into the
// game's own command list. They only measure: no barrier, state or resource
// change, and nothing at all on frames the GPU profiler does not sample.
#include "gpu_performance.hpp"
#include "native_color_capture.hpp"
#include "scene_state.hpp"
#include <safetyhook.hpp>
#include <array>
#include <cstring>
#include <mutex>

namespace {
bool ownedByD3D12(uintptr_t object){
 uintptr_t vtable{};HMODULE module{};
 return thief::readField(object,vtable)&&GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(vtable),&module)&&
  (module==GetModuleHandleW(L"D3D12Core.dll")||module==GetModuleHandleW(L"d3d12.dll")||module==GetModuleHandleW(L"D3D12SDKLayers.dll"));
}
// RenderPost keeps the render context in R14 and FrameParams in RSI at all
// five points (verified in both builds). The D3D12 list is [[R14+0x120]+8],
// as in the SSR history store at the end of RenderPost.
void mark(safetyhook::Context& c,NativeGpuMark point){
 NativeTemporalSample sample{};
 if(!nativeEyeTemporalSample(c.rsi,sample)||sample.eye>1)return;
 uintptr_t context{},list{};
 if(!thief::readField(c.r14+0x120,context)||!thief::readField(context+8,list)||!ownedByD3D12(list))return;
 markNativeGpu(reinterpret_cast<ID3D12GraphicsCommandList*>(list),sample.frame,sample.eye,point);
}
void postBegin(safetyhook::Context& c){mark(c,markPostBegin);}
void resampleEnd(safetyhook::Context& c){mark(c,markResampleEnd);}
void postEnd(safetyhook::Context& c){mark(c,markPostEnd);}
void blurEnd(safetyhook::Context& c){mark(c,markBlurEnd);}
void blurBegin(safetyhook::Context& c){mark(c,markBlurBegin);}
struct Site {uintptr_t u4,tll;std::array<unsigned char,8> u4Bytes,tllBytes;unsigned size;void(*hook)(safetyhook::Context&);const char* name;};
}
void installRenderPostTiming(){
 static std::once_flag once;std::call_once(once,[]{
  const auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
  // Each site is one whole instruction of at least five bytes, so the patch
  // never covers a branch target inside it.
  const Site sites[]{
   // After the rtMgr bookkeeping call: mov r15,[r12+8] (u4) / mov rdi,[r12+8] (tll).
   {0x192aa31,0x1a25541,{0x4d,0x8b,0x7c,0x24,0x08},{0x49,0x8b,0x7c,0x24,0x08},5,postBegin,"begin"},
   // Join point after the ResampleDepthBuffer call (both paths): mov r9,[rsp+0B8h] / [rsp+0B0h].
   {0x192b28f,0x1a25dd6,{0x4c,0x8b,0x8c,0x24,0xb8,0x00,0x00,0x00},{0x4c,0x8b,0x8c,0x24,0xb0,0x00,0x00,0x00},8,resampleEnd,"resample"},
   // Motion blur gate: cmp byte [rsi+10977h],0 (u4) / [rsi+109D7h] (tll), then call motion blur.
   {0x192c24f,0x1a26d96,{0x80,0xbe,0x77,0x09,0x01,0x00,0x00},{0x80,0xbe,0xd7,0x09,0x01,0x00,0x00},7,blurBegin,"blur"},
   // Join after motion blur, its skip branch and its assert path: mov rdx,rsi; mov rcx,r14.
   {0x192c2c1,0x1a26e08,{0x48,0x8b,0xd6,0x49,0x8b,0xce},{0x48,0x8b,0xd6,0x49,0x8b,0xce},6,blurEnd,"blur end"},
   // Epilogue after the stack cookie check: lea r11,[rsp+1100h]; R14/RSI not yet restored.
   {0x192d5b0,0x1a280d0,{0x4c,0x8d,0x9c,0x24,0x00,0x11,0x00,0x00},{0x4c,0x8d,0x9c,0x24,0x00,0x11,0x00,0x00},8,postEnd,"end"},
  };
  unsigned installed{};
  for(const auto& site:sites){
   const auto address=base+thief::gameRva(site.u4,site.tll);const auto& expected=thief::lostLegacy()?site.tllBytes:site.u4Bytes;
   std::array<unsigned char,8> actual{};
   if(!thief::readMemory(address,actual.data(),site.size)||memcmp(actual.data(),expected.data(),site.size)){logf("RenderPost GPU mark %s signature mismatch; not installed",site.name);continue;}
   auto* hook=new safetyhook::MidHook(safetyhook::create_mid(reinterpret_cast<void*>(address),site.hook));
   installed+=bool(*hook);
  }
  logf("RenderPost GPU marks installed=%u/5; sampled frames only, F1 samples every frame",installed);
 });
}
