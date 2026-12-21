#pragma once
#include "transport.hpp"
#include <cstdint>
using ExecuteNativeLists=void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*,UINT,ID3D12CommandList* const*);
// Adds timestamp-only command lists around an otherwise unchanged native batch.
void profileNativeSubmission(ID3D12CommandQueue*,UINT,ID3D12CommandList* const*,ExecuteNativeLists,uint64_t frame,unsigned eye);
void collectNativeGpuTiming(uint64_t frame,unsigned eye);
// F1 compares sparse profiling with the former every-frame GPU instrumentation.
void pollGpuPerformanceToggle();
// Points of the native RenderPost, in GPU order. Each one is a timestamp
// written into the game's own command list, on sampled frames only.
enum NativeGpuMark : unsigned {markPostBegin,markDlssBegin,markDlssEnd,markCaptureEnd,markResampleEnd,markBlurBegin,markBlurEnd,markPostEnd,nativeGpuMarkCount};
void markNativeGpu(ID3D12GraphicsCommandList*,uint64_t frame,unsigned eye,NativeGpuMark);
// Mid-hooks at RenderPost entry, after ResampleDepthBuffer, around motion blur and at its exit.
void installRenderPostTiming();
