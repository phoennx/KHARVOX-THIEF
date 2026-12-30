#pragma once
namespace thief {
// Native stereo without FrameGen: start at most one pair per XR frame, right
// after that frame's pose. A producer faster than the headset otherwise renders
// pairs the headset never shows and drops them at irregular points, so moving
// content advances in uneven steps. A slower producer never waits.
// XR thread, once per frame after the pose update.
void stereoProducerTick(bool active,double periodMs);
// Render thread, before latching the pose of a new stereo pair.
void paceStereoProducer();
}
