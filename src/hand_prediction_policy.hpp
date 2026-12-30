#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
namespace thief {
// The simulation runs one or two refreshes ahead of the render thread, and reads the
// controllers before or after the XR thread renews them. Take the pose time from the
// frame sequence instead: it then advances exactly as the rendered eyes do.
struct HandFrameClock {
 uint64_t frame{};int64_t time{};std::array<int64_t,4> steps{};unsigned next{};
 void rendered(uint64_t f,int64_t t){
  if(f>frame&&t>time&&time)steps[next++%steps.size()]=(t-time)/int64_t(f-frame);
  frame=f;time=t;
 }
 // Shortest recent step: one missed refresh must not push the hands ahead.
 int64_t target(uint64_t f)const{
  int64_t step{};for(auto s:steps)if(s&&(!step||s<step))step=s;
  return time&&step&&f>frame&&f-frame<=4?time+int64_t(f-frame)*step:0;
 }
};
// Position in the forecast, in refreshes after its first pose. An unrelated target
// (menu, cinema, long stall) keeps the first pose.
inline float handForecastPosition(int64_t target,int64_t time,int64_t period,unsigned count){
 if(!target||!time||period<=0||target<time||target-time>8*period)return 0;
 return std::min(float(target-time)/float(period),float(count-1));
}
}
