// Records the active OpenXR runtime's lens visibility masks (XR_KHR_visibility_mask)
// for both eyes, with the view FOVs they are expressed in, as JSON.
// usage: thief-xr-visibility-mask <openxr_loader.dll> <output.json>
// Needs the headset connected: the mask is only available from a session.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <cstdio>
#include <string>
#include <vector>
using Microsoft::WRL::ComPtr;

static PFN_xrGetInstanceProcAddr getProc{};
static XrInstance instance{XR_NULL_HANDLE};
template<class T> static T fn(const char* name){PFN_xrVoidFunction f{};getProc(instance,name,&f);return reinterpret_cast<T>(f);}
static bool ok(XrResult r,const char* what){if(XR_SUCCEEDED(r))return true;printf("FAIL %s result=%d\n",what,int(r));return false;}

int main(int argc,char** argv){
 if(argc<3){printf("usage: thief-xr-visibility-mask <openxr_loader.dll> <output.json>\n");return 1;}
 auto loader=LoadLibraryA(argv[1]);if(!loader){printf("FAIL loader %lu\n",GetLastError());return 1;}
 getProc=reinterpret_cast<PFN_xrGetInstanceProcAddr>(GetProcAddress(loader,"xrGetInstanceProcAddr"));if(!getProc)return 1;

 const char* exts[]{XR_KHR_D3D12_ENABLE_EXTENSION_NAME,XR_KHR_VISIBILITY_MASK_EXTENSION_NAME};
 XrInstanceCreateInfo ici{XR_TYPE_INSTANCE_CREATE_INFO};strcpy_s(ici.applicationInfo.applicationName,"thief-visibility-mask");
 ici.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,0);ici.enabledExtensionCount=2;ici.enabledExtensionNames=exts;
 if(!ok(fn<PFN_xrCreateInstance>("xrCreateInstance")(&ici,&instance),"xrCreateInstance"))return 2;
 XrInstanceProperties ip{XR_TYPE_INSTANCE_PROPERTIES};fn<PFN_xrGetInstanceProperties>("xrGetInstanceProperties")(instance,&ip);
 printf("runtime %s\n",ip.runtimeName);

 XrSystemGetInfo sgi{XR_TYPE_SYSTEM_GET_INFO};sgi.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;XrSystemId system{};
 if(!ok(fn<PFN_xrGetSystem>("xrGetSystem")(instance,&sgi,&system),"xrGetSystem (headset connected?)"))return 3;
 XrSystemProperties sp{XR_TYPE_SYSTEM_PROPERTIES};fn<PFN_xrGetSystemProperties>("xrGetSystemProperties")(instance,system,&sp);
 printf("system %s\n",sp.systemName);

 XrGraphicsRequirementsD3D12KHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR};
 if(!ok(fn<PFN_xrGetD3D12GraphicsRequirementsKHR>("xrGetD3D12GraphicsRequirementsKHR")(instance,system,&req),"graphics requirements"))return 4;
 ComPtr<IDXGIFactory4> factory;CreateDXGIFactory1(IID_PPV_ARGS(&factory));ComPtr<IDXGIAdapter1> adapter;factory->EnumAdapterByLuid(req.adapterLuid,IID_PPV_ARGS(&adapter));
 ComPtr<ID3D12Device> device;if(FAILED(D3D12CreateDevice(adapter.Get(),req.minFeatureLevel,IID_PPV_ARGS(&device)))){printf("FAIL device\n");return 5;}
 D3D12_COMMAND_QUEUE_DESC qd{};qd.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;ComPtr<ID3D12CommandQueue> queue;device->CreateCommandQueue(&qd,IID_PPV_ARGS(&queue));

 XrGraphicsBindingD3D12KHR binding{XR_TYPE_GRAPHICS_BINDING_D3D12_KHR};binding.device=device.Get();binding.queue=queue.Get();
 XrSessionCreateInfo sci{XR_TYPE_SESSION_CREATE_INFO};sci.next=&binding;sci.systemId=system;XrSession session{};
 if(!ok(fn<PFN_xrCreateSession>("xrCreateSession")(instance,&sci,&session),"xrCreateSession"))return 6;

 XrReferenceSpaceCreateInfo rs{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};rs.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;rs.poseInReferenceSpace.orientation.w=1;XrSpace space{};
 fn<PFN_xrCreateReferenceSpace>("xrCreateReferenceSpace")(session,&rs,&space);

 auto pollEvent=fn<PFN_xrPollEvent>("xrPollEvent");auto waitFrame=fn<PFN_xrWaitFrame>("xrWaitFrame");auto beginFrame=fn<PFN_xrBeginFrame>("xrBeginFrame");auto endFrame=fn<PFN_xrEndFrame>("xrEndFrame");
 bool running=false;XrTime lastTime{};unsigned frames=0;DWORD start=GetTickCount();
 while(GetTickCount()-start<15000&&frames<30){
  XrEventDataBuffer ev{XR_TYPE_EVENT_DATA_BUFFER};
  while(pollEvent(instance,&ev)==XR_SUCCESS){
   if(ev.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){auto s=reinterpret_cast<XrEventDataSessionStateChanged*>(&ev)->state;printf("session state %d\n",int(s));
    if(s==XR_SESSION_STATE_READY){XrSessionBeginInfo bi{XR_TYPE_SESSION_BEGIN_INFO};bi.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;running=ok(fn<PFN_xrBeginSession>("xrBeginSession")(session,&bi),"xrBeginSession");}}
   ev={XR_TYPE_EVENT_DATA_BUFFER};
  }
  if(!running){Sleep(10);continue;}
  XrFrameState fs{XR_TYPE_FRAME_STATE};if(!XR_SUCCEEDED(waitFrame(session,nullptr,&fs)))break;
  beginFrame(session,nullptr);lastTime=fs.predictedDisplayTime;
  XrFrameEndInfo fe{XR_TYPE_FRAME_END_INFO};fe.displayTime=fs.predictedDisplayTime;fe.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;endFrame(session,&fe);++frames;
 }
 if(!running||!lastTime){printf("FAIL session never ran\n");return 7;}

 XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO};li.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;li.displayTime=lastTime;li.space=space;
 XrViewState vs{XR_TYPE_VIEW_STATE};XrView views[2]{{XR_TYPE_VIEW},{XR_TYPE_VIEW}};uint32_t viewCount{};
 ok(fn<PFN_xrLocateViews>("xrLocateViews")(session,&li,&vs,2,&viewCount,views),"xrLocateViews");
 XrViewConfigurationView cv[2]{{XR_TYPE_VIEW_CONFIGURATION_VIEW},{XR_TYPE_VIEW_CONFIGURATION_VIEW}};uint32_t cvCount{};
 fn<PFN_xrEnumerateViewConfigurationViews>("xrEnumerateViewConfigurationViews")(instance,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,2,&cvCount,cv);

 auto getMask=fn<PFN_xrGetVisibilityMaskKHR>("xrGetVisibilityMaskKHR");
 std::string json="{\n \"runtime\": \""+std::string(ip.runtimeName)+"\",\n \"system\": \""+std::string(sp.systemName)+"\",\n \"views\": [\n";
 const char* typeNames[]{"","hidden_triangles","visible_triangles","line_loop"};
 for(uint32_t v=0;v<2;++v){
  char head[512];auto& f=views[v].fov;
  snprintf(head,sizeof head,"  {\"eye\": %u, \"recommended\": [%u, %u], \"fov\": {\"left\": %.6f, \"right\": %.6f, \"up\": %.6f, \"down\": %.6f}",v,cv[v].recommendedImageRectWidth,cv[v].recommendedImageRectHeight,f.angleLeft,f.angleRight,f.angleUp,f.angleDown);
  json+=head;
  for(int type=1;type<=3;++type){
   XrVisibilityMaskKHR mask{XR_TYPE_VISIBILITY_MASK_KHR};
   auto r=getMask(session,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,v,XrVisibilityMaskTypeKHR(type),&mask);
   std::vector<XrVector2f> verts(mask.vertexCountOutput);std::vector<uint32_t> idx(mask.indexCountOutput);
   if(XR_SUCCEEDED(r)&&(mask.vertexCountOutput||mask.indexCountOutput)){
    mask.vertexCapacityInput=uint32_t(verts.size());mask.vertices=verts.data();mask.indexCapacityInput=uint32_t(idx.size());mask.indices=idx.data();
    r=getMask(session,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,v,XrVisibilityMaskTypeKHR(type),&mask);
   }
   printf("eye %u %s result=%d vertices=%u indices=%u\n",v,typeNames[type],int(r),mask.vertexCountOutput,mask.indexCountOutput);
   json+=",\n   \""+std::string(typeNames[type])+"\": {\"result\": "+std::to_string(int(r))+", \"vertices\": [";
   for(size_t i=0;i<verts.size();++i){char b[64];snprintf(b,sizeof b,"%s[%.6f, %.6f]",i?", ":"",verts[i].x,verts[i].y);json+=b;}
   json+="], \"indices\": [";
   for(size_t i=0;i<idx.size();++i){json+=(i?", ":"")+std::to_string(idx[i]);}
   json+="]}";
  }
  json+=v?"}\n":"},\n";
 }
 json+=" ]\n}\n";
 FILE* out{};fopen_s(&out,argv[2],"wb");if(!out){printf("FAIL output\n");return 8;}fwrite(json.data(),1,json.size(),out);fclose(out);
 fn<PFN_xrRequestExitSession>("xrRequestExitSession")(session);Sleep(200);
 fn<PFN_xrEndSession>("xrEndSession")(session);fn<PFN_xrDestroySession>("xrDestroySession")(session);fn<PFN_xrDestroyInstance>("xrDestroyInstance")(instance);
 printf("written %s\n",argv[2]);return 0;
}
