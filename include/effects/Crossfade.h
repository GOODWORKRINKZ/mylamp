#pragma once

#include <stdint.h>

#include "FrameBuffer.h"
#include "ScratchBuffer.h"

namespace lamp::effects {

// Melts the last frame of the previous picture into the new one.
class Crossfade {
 public:
  static constexpr uint32_t kDurationMs = 500;

  // `shown` is what the lamp shows at this moment. A copy of it is taken only when the heap has
  // room for one: otherwise the new picture simply appears, which is better than a restart.
  void start(const FrameBuffer& shown, uint32_t nowMs);
  void blend(FrameBuffer& frame, uint32_t nowMs);
  // The new picture is simply there, and the memory is wanted elsewhere.
  void stop();

 private:
  ScratchBuffer<Rgb> previous_;  // without memory when nothing is melting
  size_t count_ = 0;             // of its pixels; 0 when nothing is melting
  uint32_t startedMs_ = 0;
};

}  // namespace lamp::effects
