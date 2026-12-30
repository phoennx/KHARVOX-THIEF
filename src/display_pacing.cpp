#include "display_pacing.hpp"
#include <windows.h>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
namespace thief {
namespace {
std::mutex mutex;std::condition_variable changed;
bool active{};uint64_t ticks{},heartbeat{};double periodMs{};
}
void stereoProducerTick(bool on,double period){
 {std::lock_guard lock(mutex);active=on;periodMs=period;heartbeat=GetTickCount64();ticks+=on;}
 changed.notify_all();
}
// Bounded: a stalled XR thread (focus loss, menu, failure) never holds the render thread.
void paceStereoProducer(){
 static uint64_t started{};
 std::unique_lock lock(mutex);
 if(active&&GetTickCount64()-heartbeat<100)
  changed.wait_for(lock,std::chrono::microseconds(int64_t(periodMs*2000)),[]{return !active||ticks>started;});
 started=ticks;
}
}
