#include "cached_upload_heaps.hpp"
#include <windows.h>
#include <d3d12.h>
#include <safetyhook.hpp>
#include <atomic>
#include <intrin.h>
#include <mutex>

void logf(const char* fmt,...);

// The PC port writes per-draw instance records straight into D3D12 upload
// memory and then reads flags back from the same records while recording
// draws (DrawablePrototypeInstances, u4+0x19b9aa7 `cmp [rax+0C8h],0`). Upload
// heaps are write-combined, so every such read bypasses the CPU caches: in
// stereo this one load was about a quarter of all job-worker CPU samples.
// Large upload heaps are created instead as custom heaps with write-back CPU
// pages in system memory (L0) - the readback heap's coherent page property,
// valid on discrete adapters. The GPU reads the same system memory, now
// snooped, so contents and lifetimes are unchanged; only CPU caching differs.
// THIEF_CACHED_UPLOAD_HEAPS=0 keeps the native write-combined heaps.
namespace {
using CreateDeviceFn=HRESULT(WINAPI*)(IUnknown*,D3D_FEATURE_LEVEL,REFIID,void**);
safetyhook::InlineHook createDeviceHook,committedHook,heapHook,committed1Hook,heap1Hook;
std::atomic<bool> convert{true};
UINT64 minimumBytes=32ull<<20;
std::atomic<unsigned> converted{},observed{};
std::atomic<UINT64> convertedBytes{};

bool large(const D3D12_HEAP_PROPERTIES* p,UINT64 bytes){
 if(!p||bytes<minimumBytes)return false;
 if(p->Type==D3D12_HEAP_TYPE_UPLOAD)return true;
 return p->Type==D3D12_HEAP_TYPE_CUSTOM&&p->CPUPageProperty==D3D12_CPU_PAGE_PROPERTY_WRITE_COMBINE&&p->MemoryPoolPreference==D3D12_MEMORY_POOL_L0;
}
D3D12_HEAP_PROPERTIES cached(const D3D12_HEAP_PROPERTIES& p){
 D3D12_HEAP_PROPERTIES c=p;c.Type=D3D12_HEAP_TYPE_CUSTOM;c.CPUPageProperty=D3D12_CPU_PAGE_PROPERTY_WRITE_BACK;c.MemoryPoolPreference=D3D12_MEMORY_POOL_L0;return c;
}
void note(const char* what,UINT64 bytes,bool done,HRESULT hr,void* caller){
 const auto n=++observed;
 if(done&&SUCCEEDED(hr)){++converted;convertedBytes+=bytes;}
 if(n<=32)logf("cached upload heaps %s bytes=%llu converted=%d hr=%08lx caller=u4+%llx totalConverted=%u/%lluMiB",what,bytes,done,hr,
  static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(caller)-reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))),converted.load(),convertedBytes.load()>>20);
}
UINT64 bufferBytes(const D3D12_RESOURCE_DESC* d){return d&&d->Dimension==D3D12_RESOURCE_DIMENSION_BUFFER?d->Width:0;}

HRESULT STDMETHODCALLTYPE committed(ID3D12Device* d,const D3D12_HEAP_PROPERTIES* p,D3D12_HEAP_FLAGS f,const D3D12_RESOURCE_DESC* r,D3D12_RESOURCE_STATES s,const D3D12_CLEAR_VALUE* c,REFIID iid,void** out){
 const auto bytes=bufferBytes(r);
 if(!large(p,bytes))return committedHook.stdcall<HRESULT>(d,p,f,r,s,c,iid,out);
 const bool done=convert.load();const auto alt=cached(*p);
 auto hr=committedHook.stdcall<HRESULT>(d,done?&alt:p,f,r,s,c,iid,out);
 if(done&&FAILED(hr)){note("committed-fallback",bytes,false,hr,_ReturnAddress());return committedHook.stdcall<HRESULT>(d,p,f,r,s,c,iid,out);}
 note("committed",bytes,done,hr,_ReturnAddress());return hr;
}
HRESULT STDMETHODCALLTYPE committed1(ID3D12Device4* d,const D3D12_HEAP_PROPERTIES* p,D3D12_HEAP_FLAGS f,const D3D12_RESOURCE_DESC* r,D3D12_RESOURCE_STATES s,const D3D12_CLEAR_VALUE* c,ID3D12ProtectedResourceSession* session,REFIID iid,void** out){
 const auto bytes=bufferBytes(r);
 if(!large(p,bytes))return committed1Hook.stdcall<HRESULT>(d,p,f,r,s,c,session,iid,out);
 const bool done=convert.load();const auto alt=cached(*p);
 auto hr=committed1Hook.stdcall<HRESULT>(d,done?&alt:p,f,r,s,c,session,iid,out);
 if(done&&FAILED(hr)){note("committed1-fallback",bytes,false,hr,_ReturnAddress());return committed1Hook.stdcall<HRESULT>(d,p,f,r,s,c,session,iid,out);}
 note("committed1",bytes,done,hr,_ReturnAddress());return hr;
}
HRESULT STDMETHODCALLTYPE heap(ID3D12Device* d,const D3D12_HEAP_DESC* desc,REFIID iid,void** out){
 if(!desc||!large(&desc->Properties,desc->SizeInBytes))return heapHook.stdcall<HRESULT>(d,desc,iid,out);
 const bool done=convert.load();auto alt=*desc;alt.Properties=cached(desc->Properties);
 auto hr=heapHook.stdcall<HRESULT>(d,done?&alt:desc,iid,out);
 if(done&&FAILED(hr)){note("heap-fallback",desc->SizeInBytes,false,hr,_ReturnAddress());return heapHook.stdcall<HRESULT>(d,desc,iid,out);}
 note("heap",desc->SizeInBytes,done,hr,_ReturnAddress());return hr;
}
HRESULT STDMETHODCALLTYPE heap1(ID3D12Device4* d,const D3D12_HEAP_DESC* desc,ID3D12ProtectedResourceSession* session,REFIID iid,void** out){
 if(!desc||!large(&desc->Properties,desc->SizeInBytes))return heap1Hook.stdcall<HRESULT>(d,desc,session,iid,out);
 const bool done=convert.load();auto alt=*desc;alt.Properties=cached(desc->Properties);
 auto hr=heap1Hook.stdcall<HRESULT>(d,done?&alt:desc,session,iid,out);
 if(done&&FAILED(hr)){note("heap1-fallback",desc->SizeInBytes,false,hr,_ReturnAddress());return heap1Hook.stdcall<HRESULT>(d,desc,session,iid,out);}
 note("heap1",desc->SizeInBytes,done,hr,_ReturnAddress());return hr;
}

void hookDevice(ID3D12Device* device){
 static std::once_flag once;std::call_once(once,[device]{
  auto table=*reinterpret_cast<void***>(device);
  committedHook=safetyhook::create_inline(table[27],reinterpret_cast<void*>(&committed));
  heapHook=safetyhook::create_inline(table[28],reinterpret_cast<void*>(&heap));
  ID3D12Device4* four{};
  if(SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&four)))){
   auto t4=*reinterpret_cast<void***>(four);
   if(t4[53]!=table[27])committed1Hook=safetyhook::create_inline(t4[53],reinterpret_cast<void*>(&committed1));
   if(t4[54]!=table[28])heap1Hook=safetyhook::create_inline(t4[54],reinterpret_cast<void*>(&heap1));
   four->Release();
  }
  logf("cached upload heaps device hooks committed=%d heap=%d committed1=%d heap1=%d convert=%d minimumMiB=%llu",
   bool(committedHook),bool(heapHook),bool(committed1Hook),bool(heap1Hook),convert.load(),minimumBytes>>20);
 });
}
HRESULT WINAPI createDevice(IUnknown* adapter,D3D_FEATURE_LEVEL level,REFIID iid,void** out){
 auto hr=createDeviceHook.stdcall<HRESULT>(adapter,level,iid,out);
 if(SUCCEEDED(hr)&&out&&*out){
  ID3D12Device* device{};
  if(SUCCEEDED(static_cast<IUnknown*>(*out)->QueryInterface(IID_PPV_ARGS(&device)))){hookDevice(device);device->Release();}
 }
 return hr;
}
}

void installCachedUploadHeaps(){
 static std::once_flag once;std::call_once(once,[]{
  wchar_t flag[2]{};GetEnvironmentVariableW(L"THIEF_CACHED_UPLOAD_HEAPS",flag,2);
  if(flag[0]==L'0')convert=false;
  wchar_t mb[16]{};if(GetEnvironmentVariableW(L"THIEF_CACHED_UPLOAD_MIN_MB",mb,16)){auto v=wcstoull(mb,nullptr,10);if(v)minimumBytes=v<<20;}
  auto module=LoadLibraryW(L"d3d12.dll");
  auto target=module?GetProcAddress(module,"D3D12CreateDevice"):nullptr;
  if(target)createDeviceHook=safetyhook::create_inline(reinterpret_cast<void*>(target),reinterpret_cast<void*>(&createDevice));
  logf("cached upload heaps installed=%d convert=%d",bool(createDeviceHook),convert.load());
 });
}
