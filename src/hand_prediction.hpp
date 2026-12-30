#pragma once
#include "input/controller_tracking.hpp"
#include "hand_prediction_policy.hpp"
#include <array>
namespace thief {
// Tracked hand poses at the frame's own pose time and the next refreshes.
struct HandForecast {
 static constexpr unsigned count=4;
 XrTime time{};XrDuration period{};
 std::array<std::array<std::array<XrPosef,2>,2>,count> poses{}; // [step][hand][grip,aim]
 std::array<bool,2> valid{};
};
// XR thread. Wraps the runtime loader so the action spaces made by hands::attach are known here.
PFN_xrGetInstanceProcAddr handForecastLoader(PFN_xrGetInstanceProcAddr);
HandForecast locateHandForecast(XrSpace local,XrTime time,XrDuration period);
// Animation solves the hands of one simulated frame, its camera commit closes that
// frame, and the render thread later latches it with the pose time of the eyes.
uint64_t closeHandFrame();
void handFrameRendered(uint64_t frame,XrTime poseTime);
// Moves the live hands of a snapshot to the pose time its frame will be rendered for.
void predictHands(circle::motor::hands::Snapshot&,const HandForecast&,const std::array<bool,2>& live);
}
