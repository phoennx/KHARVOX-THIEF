#include "gpu_performance.hpp"
#include "stereo_timing.hpp"
#include "diagnostic_input.hpp"
#include <wrl/client.h>
#include <array>
#include <algorithm>
#include <vector>
#include <mutex>
#include <cstdio>
#include <string>
#include <atomic>
using Microsoft::WRL::ComPtr;
namespace {
constexpr unsigned markRing=4; // frames of marker queries in flight, per eye
constexpr UINT64 readbackBytes=8*(2+nativeGpuMarkCount);
struct Slot {
 ComPtr<ID3D12CommandAllocator> allocator;
 ComPtr<ID3D12GraphicsCommandList> begin,end;
 ComPtr<ID3D12QueryHeap> queries;
 ComPtr<ID3D12Resource> readback;
 ComPtr<ID3D12Fence> fence;
 ComPtr<ID3D12CommandQueue> queue;
 ComPtr<ID3D12Device> owner;
 uint64_t value{},frame{},frequency{},sequence{};unsigned eye{},lists{},ordinal{},marks{};bool pending{};
 bool create(ID3D12CommandQueue* q){
  ComPtr<ID3D12Device> device;if(FAILED(q->GetDevice(IID_PPV_ARGS(&device))))return false;
  D3D12_QUERY_HEAP_DESC query{};query.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;query.Count=2;
  D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_READBACK;
  D3D12_RESOURCE_DESC desc{};desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;desc.Width=readbackBytes;desc.Height=1;desc.DepthOrArraySize=desc.MipLevels=desc.SampleDesc.Count=1;desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  if(FAILED(q->GetTimestampFrequency(&frequency))||!frequency||FAILED(device->CreateQueryHeap(&query,IID_PPV_ARGS(&queries)))||
     FAILED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&readback)))||
     FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator)))||
     FAILED(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(&begin)))||
     FAILED(begin->Close())||
     FAILED(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(&end)))||
     FAILED(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence))))return false;
  if(FAILED(end->Close()))return false;queue=q;owner=device;return true;
 }
};
// Raw GPU ticks of one eye: first batch begin, last batch end and RenderPost
// marks. A mark is taken from the latest batch whose end list resolved it.
struct FrameSum {uint64_t frame{},frequency{},first{UINT64_MAX},last{},mark[nativeGpuMarkCount]{},markSequence[nativeGpuMarkCount]{};double ms{};unsigned batches{},lists{};};
struct BatchSum {double ms{},lists{};unsigned count{};};
// Durations between marks, in GPU order. Each needs both of its points.
enum Segment : unsigned {segBeforePost,segPostBeforeDlss,segDlss,segCapture,segResample,segPostAfterResample,segBeforeBlur,segBlur,segAfterBlur,segAfterPost,segPost,segSpan,segmentCount};
struct SegmentSum {double ms{};unsigned count{};};
struct Marks {ComPtr<ID3D12Device> device;ComPtr<ID3D12QueryHeap> heap;uint64_t frame[markRing*2]{};unsigned recorded[markRing*2]{};uint64_t duplicates{};bool failed{};};
struct Profiler {std::mutex mutex;std::array<Slot,32> slots;std::array<FrameSum,2> sums;bool failed{};uint64_t skipped{},lastLog{};double sum[2]{};unsigned eyes[2]{},batches[2]{},lists[2]{};uint64_t ordinalFrame[2]{};unsigned nextOrdinal[2]{};BatchSum breakdown[2][16]{};
 uint64_t samplingFrame{},sequence{};bool sampleFrame{};Marks marks;SegmentSum segments[2][segmentCount]{};
};
// Timestamp/resolve lists and per-batch Signals are instrumentation, not native
// synchronization. Keep ordinary frames completely free of these GPU commands.
// A single decision covers BOTH eyes and every native batch of the sampled pair.
std::atomic<bool> continuousProfiling{false};
// Decided by frame number alone, so RenderPost marks recorded before the
// frame's first submission agree with the batches that resolve them.
bool sampledFrame(uint64_t frame){return continuousProfiling.load()||frame%32==0;}
Profiler& profiler(){static auto* p=new Profiler;return *p;} // Keep pending GPU objects alive at shutdown.
void poll(Profiler& p){
 for(auto& slot:p.slots)if(slot.pending){
  auto completed=slot.fence->GetCompletedValue();if(completed==UINT64_MAX){p.failed=true;return;}if(completed<slot.value)continue;
  uint64_t* values{};D3D12_RANGE read{0,SIZE_T(readbackBytes)};
  if(FAILED(slot.readback->Map(0,&read,reinterpret_cast<void**>(&values)))){p.failed=true;return;}
  uint64_t begin=values[0],end=values[1],mark[nativeGpuMarkCount]{};for(unsigned m=0;m<nativeGpuMarkCount;++m)mark[m]=values[2+m];
  D3D12_RANGE written{0,0};slot.readback->Unmap(0,&written);
  if(end>=begin){const double ms=double(end-begin)*1000/slot.frequency;auto& sum=p.sums[slot.eye];if(sum.frame!=slot.frame)sum={slot.frame};sum.ms+=ms;++sum.batches;sum.lists+=slot.lists;
   sum.frequency=slot.frequency;sum.first=std::min(sum.first,begin);sum.last=std::max(sum.last,end);
   for(unsigned m=0;m<nativeGpuMarkCount;++m)if((slot.marks>>m&1)&&slot.sequence>sum.markSequence[m]){sum.mark[m]=mark[m];sum.markSequence[m]=slot.sequence;}
   auto& batch=p.breakdown[slot.eye][slot.ordinal];batch.ms+=ms;batch.lists+=slot.lists;++batch.count;}
  slot.pending=false;
 }
}
}
void profileNativeSubmission(ID3D12CommandQueue* q,UINT count,ID3D12CommandList* const* lists,ExecuteNativeLists execute,uint64_t frame,unsigned eye){
 if(!count||count>1536||eye>1){execute(q,count,lists);return;}
 auto& p=profiler();std::unique_lock lock(p.mutex);
 if(p.samplingFrame!=frame){p.samplingFrame=frame;p.sampleFrame=sampledFrame(frame);}
 if(!p.sampleFrame){lock.unlock();execute(q,count,lists);return;}
 poll(p);
 Slot* slot=nullptr;if(!p.failed)for(auto& s:p.slots)if(!s.pending&&(!s.queue||s.queue.Get()==q)){slot=&s;break;}
 if(!slot){++p.skipped;lock.unlock();execute(q,count,lists);return;}
 if((!slot->queue&&!slot->create(q))||FAILED(slot->allocator->Reset())||FAILED(slot->begin->Reset(slot->allocator.Get(),nullptr))){
  p.failed=true;logf("native GPU timestamps unavailable; native submission unchanged");lock.unlock();execute(q,count,lists);return;
 }
 slot->begin->EndQuery(slot->queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
 // One allocator can back multiple closed lists, but only ONE recording list.
 if(FAILED(slot->begin->Close())||FAILED(slot->end->Reset(slot->allocator.Get(),nullptr))){p.failed=true;logf("native GPU timestamp end-list reset failed");lock.unlock();execute(q,count,lists);return;}
 slot->end->EndQuery(slot->queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);
 slot->end->ResolveQueryData(slot->queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,slot->readback.Get(),0);
 // RenderPost marks recorded so far for this eye. The lists holding them are
 // closed before submission; a mark resolved before its own list executes is
 // replaced by the eye's later batches (highest sequence wins in poll).
 slot->marks=0;{auto& m=p.marks;const unsigned ring=unsigned(frame%markRing)*2+eye;
  if(m.heap&&m.frame[ring]==frame&&m.device&&m.device.Get()==slot->owner.Get())for(unsigned mark=0;mark<nativeGpuMarkCount;++mark)if(m.recorded[ring]>>mark&1){
   slot->end->ResolveQueryData(m.heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,ring*nativeGpuMarkCount+mark,1,slot->readback.Get(),8*(2+mark));slot->marks|=1u<<mark;}}
 if(FAILED(slot->end->Close())){p.failed=true;lock.unlock();execute(q,count,lists);return;}
 std::vector<ID3D12CommandList*> batch;batch.reserve(count+2);batch.push_back(slot->begin.Get());batch.insert(batch.end(),lists,lists+count);batch.push_back(slot->end.Get());
 if(p.ordinalFrame[eye]!=frame){p.ordinalFrame[eye]=frame;p.nextOrdinal[eye]=0;}
 slot->ordinal=std::min(p.nextOrdinal[eye]++,15u);
 slot->frame=frame;slot->eye=eye;slot->lists=count;slot->sequence=++p.sequence;slot->pending=true;
 execute(q,UINT(batch.size()),batch.data());
 if(FAILED(q->Signal(slot->fence.Get(),++slot->value))){p.failed=true;logf("native GPU timestamp signal failed; marker resources retained");}
}
void pollGpuPerformanceToggle(){
 static bool down{},reported{};const bool pressed=debugHotkeyDown(VK_F1);
 if(pressed&&!down&&diagnosticGameFocused()){continuousProfiling=!continuousProfiling.load();reported=false;}
 down=pressed;
 if(!reported){reported=true;logf("native GPU profiling continuous=%d sampledEvery=32; F1 comparison, native fences and fresh-pair counters unchanged",continuousProfiling.load());}
}
void collectNativeGpuTiming(uint64_t frame,unsigned eye){
 if(eye>1)return;auto& p=profiler();std::lock_guard lock(p.mutex);poll(p);if(p.failed)return;
 auto& sample=p.sums[eye];if(sample.frame!=frame||!sample.batches)return;
 p.sum[eye]+=sample.ms;++p.eyes[eye];p.batches[eye]+=sample.batches;p.lists[eye]+=sample.lists;
 {// A mark counts only inside this eye's own GPU span: a stale query from an
  // earlier frame, or one resolved before its list ran, falls outside it.
  auto valid=[&](unsigned m){return sample.markSequence[m]&&sample.mark[m]>=sample.first&&sample.mark[m]<=sample.last;};
  auto add=[&](Segment segment,uint64_t from,uint64_t to){if(to<from)return;auto& sum=p.segments[eye][segment];sum.ms+=double(to-from)*1000/sample.frequency;++sum.count;};
  const auto& m=sample.mark;const bool post=valid(markPostBegin),dlss=valid(markDlssBegin)&&valid(markDlssEnd),capture=dlss&&valid(markCaptureEnd),resample=valid(markResampleEnd),blur=valid(markBlurBegin)&&valid(markBlurEnd),end=valid(markPostEnd);
  if(sample.frequency&&sample.last>=sample.first){
   add(segSpan,sample.first,sample.last);
   if(post)add(segBeforePost,sample.first,m[markPostBegin]);
   if(post&&dlss)add(segPostBeforeDlss,m[markPostBegin],m[markDlssBegin]);
   if(dlss)add(segDlss,m[markDlssBegin],m[markDlssEnd]);
   // The mod's own copy of the DLSS output sits between DLSS and the resample.
   if(capture)add(segCapture,m[markDlssEnd],m[markCaptureEnd]);
   if(resample&&(capture||dlss))add(segResample,m[capture?markCaptureEnd:markDlssEnd],m[markResampleEnd]);
   if(resample&&end)add(segPostAfterResample,m[markResampleEnd],m[markPostEnd]);
   // Motion blur (motion-blur-new.cpp) between its gate and RenderPost's join.
   if(resample&&blur)add(segBeforeBlur,m[markResampleEnd],m[markBlurBegin]);
   if(blur)add(segBlur,m[markBlurBegin],m[markBlurEnd]);
   if(blur&&end)add(segAfterBlur,m[markBlurEnd],m[markPostEnd]);
   if(end)add(segAfterPost,m[markPostEnd],sample.last);
   if(post&&end)add(segPost,m[markPostBegin],m[markPostEnd]);
  }}
 sample={};
 auto now=GetTickCount64();if(!p.lastLog){p.lastLog=now;return;}if(now-p.lastLog<3000||!p.eyes[0]||!p.eyes[1])return;
 logf("native GPU timestamp batches eyeMs=(%.3f %.3f) batchesPerEye=(%.2f %.2f) listsPerEye=(%.2f %.2f) samples=(%u %u) skipped=%llu; queue batch spans include dependencies, exclude CPU recording",p.sum[0]/p.eyes[0],p.sum[1]/p.eyes[1],double(p.batches[0])/p.eyes[0],double(p.batches[1])/p.eyes[1],double(p.lists[0])/p.eyes[0],double(p.lists[1])/p.eyes[1],p.eyes[0],p.eyes[1],p.skipped);
 // Batch order is submission order, NOT a render-pass label. The RenderPost
 // segments below come from code-placed marks, not from list position.
 for(unsigned eyeIndex=0;eyeIndex<2;++eyeIndex){std::string detail;
  for(unsigned ordinal=0;ordinal<16;++ordinal){auto& batch=p.breakdown[eyeIndex][ordinal];if(!batch.count)continue;
   char part[120]{};snprintf(part,sizeof(part)," %u:%.3fms/%.1flists/n%u",ordinal,batch.ms/batch.count,batch.lists/batch.count,batch.count);detail+=part;batch={};}
  logf("native GPU batch breakdown eye=%u%s; ordinal only, index15 includes overflow",eyeIndex,detail.c_str());}
 // Per-eye GPU timeline from first batch begin to last batch end, cut at the
 // RenderPost marks. Gaps between batches stay in the segment they fall in.
 static const char* names[segmentCount]{"beforePost","postBeforeDlss","dlss","modCopy","resampleDepth","postAfterResample","beforeBlur","motionBlur","afterBlur","afterPost","post","eyeSpan"};
 double average[2][segmentCount]{};
 for(unsigned eyeIndex=0;eyeIndex<2;++eyeIndex){std::string detail;
  for(unsigned segment=0;segment<segmentCount;++segment){auto& sum=p.segments[eyeIndex][segment];if(!sum.count)continue;average[eyeIndex][segment]=sum.ms/sum.count;
   char part[80]{};snprintf(part,sizeof(part)," %s=%.3f/n%u",names[segment],average[eyeIndex][segment],sum.count);detail+=part;}
  logf("native GPU RenderPost segments eye=%u%s; ms on the GPU timeline, marks in native lists",eyeIndex,detail.c_str());}
 const auto pair=[&](Segment segment){return p.segments[0][segment].count&&p.segments[1][segment].count?average[0][segment]+average[1][segment]:0.0;};
 const double span=pair(segSpan),post=pair(segPost),dlss=pair(segDlss),resample=pair(segResample),blur=pair(segBlur);
 if(span>0&&post>0)logf("native GPU RenderPost pair post=%.3f ms of span=%.3f ms (%.1f%%) dlss=%.3f resampleDepth=%.3f motionBlur=%.3f markDuplicates=%llu",post,span,100*post/span,dlss,resample,blur,p.marks.duplicates);
 for(auto& eyeSegments:p.segments)for(auto& sum:eyeSegments)sum={};
 {auto& out=thief::renderPerformanceState();std::lock_guard guard(out.mutex);out.value.gpuBatches=p.sum[0]/p.eyes[0]+p.sum[1]/p.eyes[1];out.value.gpuUpdated=now;
  out.value.gpuSpan=span;out.value.gpuPost=post;out.value.gpuDlss=dlss;}
 p.lastLog=now;for(unsigned i=0;i<2;++i){p.sum[i]=0;p.eyes[i]=p.batches[i]=p.lists[i]=0;}p.skipped=0;
}
void markNativeGpu(ID3D12GraphicsCommandList* list,uint64_t frame,unsigned eye,NativeGpuMark mark){
 if(!list||eye>1||mark>=nativeGpuMarkCount||!sampledFrame(frame)||list->GetType()!=D3D12_COMMAND_LIST_TYPE_DIRECT)return;
 ComPtr<ID3D12Device> device;if(FAILED(list->GetDevice(IID_PPV_ARGS(&device))))return;
 auto& p=profiler();std::lock_guard lock(p.mutex);auto& m=p.marks;if(m.failed)return;
 if(!m.heap){
  D3D12_QUERY_HEAP_DESC desc{};desc.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;desc.Count=markRing*2*nativeGpuMarkCount;
  if(FAILED(device->CreateQueryHeap(&desc,IID_PPV_ARGS(&m.heap)))){m.failed=true;logf("native GPU RenderPost marks unavailable: query heap");return;}
  m.device=device;logf("native GPU RenderPost marks active; timestamps in native lists on sampled frames only");
 }
 if(m.device.Get()!=device.Get())return;
 const unsigned ring=unsigned(frame%markRing)*2+eye;
 if(m.frame[ring]!=frame){m.frame[ring]=frame;m.recorded[ring]=0;}
 // A second RenderPost in one eye would overwrite the mark; count it.
 if(m.recorded[ring]>>mark&1)++m.duplicates;
 list->EndQuery(m.heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,ring*nativeGpuMarkCount+mark);m.recorded[ring]|=1u<<mark;
}
