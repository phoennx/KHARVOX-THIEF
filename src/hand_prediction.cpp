#include "hand_prediction.hpp"
#include "alpha_settings.hpp"
#include <cmath>
#include <cstring>
#include <mutex>
void logf(const char*,...);
namespace thief {
namespace {
std::mutex mutex;HandFrameClock clock;uint64_t closed{};
PFN_xrGetInstanceProcAddr loader{};PFN_xrCreateActionSpace createSpace{};PFN_xrLocateSpace locateSpace{};
// hands::attach creates grip then aim for the left hand, then the right hand.
std::array<XrSpace,4> spaces{};unsigned created{};
XRAPI_ATTR XrResult XRAPI_CALL createActionSpace(XrSession session,const XrActionSpaceCreateInfo* info,XrSpace* space){
 const auto result=createSpace(session,info,space);
 if(XR_SUCCEEDED(result)&&created<spaces.size())spaces[created++]=*space;
 return result;
}
XRAPI_ATTR XrResult XRAPI_CALL loadFunction(XrInstance instance,const char* name,PFN_xrVoidFunction* function){
 const auto result=loader(instance,name,function);
 if(XR_FAILED(result)||!name||!function)return result;
 if(!strcmp(name,"xrCreateActionSpace")){createSpace=reinterpret_cast<PFN_xrCreateActionSpace>(*function);*function=reinterpret_cast<PFN_xrVoidFunction>(createActionSpace);}
 else if(!strcmp(name,"xrLocateSpace"))locateSpace=reinterpret_cast<PFN_xrLocateSpace>(*function);
 return result;
}
bool usable(const XrPosef& p){
 const auto& q=p.orientation;const float norm=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
 return std::isfinite(p.position.x)&&std::isfinite(p.position.y)&&std::isfinite(p.position.z)&&std::isfinite(norm)&&std::abs(norm-1)<=.05f;
}
XrPosef blend(const XrPosef& a,const XrPosef& b,float t){
 const auto& p=a.orientation;auto q=b.orientation;
 if(p.x*q.x+p.y*q.y+p.z*q.z+p.w*q.w<0)q={-q.x,-q.y,-q.z,-q.w};
 q={p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t,p.z+(q.z-p.z)*t,p.w+(q.w-p.w)*t};
 const float n=1/std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);
 const auto& u=a.position;const auto& v=b.position;
 return {{q.x*n,q.y*n,q.z*n,q.w*n},{u.x+(v.x-u.x)*t,u.y+(v.y-u.y)*t,u.z+(v.z-u.z)*t}};
}
}
PFN_xrGetInstanceProcAddr handForecastLoader(PFN_xrGetInstanceProcAddr runtime){
 loader=runtime;created=0;spaces={};createSpace=nullptr;locateSpace=nullptr;return loadFunction;
}
HandForecast locateHandForecast(XrSpace local,XrTime time,XrDuration period){
 static const bool enabled=alphaFlag("THIEF_SMOOTH_HANDS",true);
 HandForecast out;
 if(!enabled||created!=spaces.size()||!locateSpace||time<=0||period<=0)return out;
 out.time=time;out.period=period;
 for(unsigned h=0;h<2;++h){
  bool ok=true;
  for(unsigned step=0;step<HandForecast::count&&ok;++step)for(unsigned aim=0;aim<2&&ok;++aim){
   XrSpaceLocation at{XR_TYPE_SPACE_LOCATION};
   constexpr auto valid=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
   ok=XR_SUCCEEDED(locateSpace(spaces[2*h+aim],local,time+step*period,&at))&&(at.locationFlags&valid)==valid&&usable(at.pose);
   out.poses[step][h][aim]=at.pose;
  }
  out.valid[h]=ok;
 }
 return out;
}
uint64_t closeHandFrame(){std::lock_guard lock(mutex);return ++closed;}
void handFrameRendered(uint64_t frame,XrTime poseTime){std::lock_guard lock(mutex);clock.rendered(frame,poseTime);}
void predictHands(circle::motor::hands::Snapshot& out,const HandForecast& forecast,const std::array<bool,2>& live){
 if(!forecast.time)return;
 int64_t target;{std::lock_guard lock(mutex);target=clock.target(closed+1);}
 const float at=handForecastPosition(target,forecast.time,forecast.period,HandForecast::count);
 const unsigned from=std::min(unsigned(at),HandForecast::count-2);
 for(unsigned h=0;h<2;++h)if(live[h]&&forecast.valid[h]){
  const auto& a=forecast.poses[from][h];const auto& b=forecast.poses[from+1][h];
  out.hands[h].grip=blend(a[0],b[0],at-from);
  if(out.hands[h].aimTracked)out.hands[h].aim=blend(a[1],b[1],at-from);
 }
 out.time=forecast.time+XrDuration(double(at)*double(forecast.period));
}
}
