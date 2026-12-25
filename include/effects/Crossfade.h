#pragma once

#include <stdint.h>

#include <vector>

#include "FrameBuffer.h"

namespace lamp::effects {

// Melts the last frame of the previous picture into the new one.
class Crossfade {
 public:
  static constexpr uint32_t kDurationMs = 500;

  // `shown` is what the lamp shows at this moment.
  void start(const FrameBuffer& shown, uint32_t nowMs);
  void blend(FrameBuffer& frame, uint32_t nowMs);

 private:
  std::vector<Rgb> previous_;  // empty when nothing is melting
  uint32_t startedMs_ = 0;
};

}  // namespace lamp::effects
