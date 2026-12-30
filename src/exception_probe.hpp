#pragma once
#include <cstdint>
void installExceptionProbe();
void markRenderProbe(uint64_t frame,uint32_t phase);
void markPlayerDeathForDump();
// Set while scene_state's guarded readMemory copies native memory, so the
// first-chance observer ignores the access faults that read reports as false.
inline thread_local bool guardedNativeRead{};
