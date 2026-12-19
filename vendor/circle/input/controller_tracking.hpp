#pragma once
#include <openxr/openxr.h>
#include <array>
#include <cstdint>
namespace circle::motor::hands {
enum class Profile { Unknown, Touch, TouchPlus, TouchPro, Index };
struct Hand {
 XrPosef grip{},aim{}; XrVector3f velocity{}; XrVector2f stick{};
 float trigger{},squeeze{}; bool lower{},upper{},click{},menu{};
 bool tracked{},aimTracked{},velocityValid{},thumbRest{};
 // THIEF adaptation: retain grip closure separately from Index pressure.
 Profile profile{};float squeezeForce{},trackpadForce{};XrVector2f trackpad{};
 bool trackpadTouch{},triggerTouch{},stickTouch{},lowerTouch{},upperTouch{};
 // Digital face input remains available when the pose is briefly occluded.
 bool lowerActive{};
};
// THIEF: head and hands share the same local space and prediction time for
// physical shoulder gestures; no rendered camera/world scale is involved.
struct Snapshot {std::array<Hand,2> hands{};XrTime time{};uint64_t tick{},sequence{},session{},bindingsEpoch{};bool focused{};XrPosef head{};bool headTracked{};};
bool attach(PFN_xrGetInstanceProcAddr,XrInstance,XrSession,XrSpace,bool touchPlus,bool touchPro=false);
void interactionProfilesChanged(); // XR thread, after profile-changed event.
void sync(XrTime,bool focused,const XrPosef* trackedHead=nullptr);
void detach();
Snapshot latest();
Snapshot atTime(XrTime);
// Called only by a verified native event adapter. Queued for the XR thread;
// stale/tracking-lost requests are discarded, never replayed after focus loss.
bool requestGameRumble(uint16_t low, uint16_t high);
bool requestHaptic(unsigned hand,float amplitude,uint32_t durationMs);
}
