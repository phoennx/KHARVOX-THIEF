#pragma once
// THIEF adaptation: the donor's only vkcore dependency is its logging function.
// No Vulkan headers, engine hooks, or donor game input IDs are required.
extern void logf(const char*,...);
namespace circlevr::vkcore { using ::logf; }
