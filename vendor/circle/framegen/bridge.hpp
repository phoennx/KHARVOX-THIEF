#pragma once
// Camera payload extracted unchanged from Circle src/framegen/bridge.hpp.
// Copyright (c) 2026 dariulone. MIT: licenses/frame-generation-MIT.txt.
#include <array>
#include <cstdint>
namespace circle::fg {
struct Camera {
 std::array<float,16> viewToClip{},clipToView{},lens{},clipToPrev{},prevToClip{};
 // THIEF motionScale: multiply raw MV to obtain normalized UV displacement.
 std::array<float,2> jitter{},motionScale{},pinhole{};
 std::array<float,3> position{},up{},right{},forward{};
 float nearPlane{},farPlane{},fov{},aspect{},invalidMotion{};
 uint8_t inverted{},cameraMotion{},motion3d{},reset{},orthographic{},dilated{},jittered{},padding[5]{};
};
static_assert(sizeof(Camera)==424);
}
