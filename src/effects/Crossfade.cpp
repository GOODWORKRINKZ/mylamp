#include "effects/Crossfade.h"

#include <string.h>

namespace lamp::effects {

void Crossfade::start(const FrameBuffer& shown, uint32_t nowMs) {
  const std::vector<Rgb>& pixels = shown.pixels();
  count_ = previous_.reserve(pixels.size()) ? pixels.size() : 0;
  if (count_ == 0) return;
  memcpy(previous_.data(), pixels.data(), count_ * sizeof(Rgb));
  startedMs_ = nowMs;
}

void Crossfade::blend(FrameBuffer& frame, uint32_t nowMs) {
  if (count_ == 0) {
    return;
  }
  const uint32_t passed = nowMs - startedMs_;
  if (passed >= kDurationMs) {
    previous_.release();  // The memory is wanted elsewhere.
    count_ = 0;
    return;
  }
  frame.mix(previous_.data(), count_, static_cast<uint8_t>(255U - passed * 255U / kDurationMs));
}

}  // namespace lamp::effects
