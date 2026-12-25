#include "effects/Crossfade.h"

namespace lamp::effects {

void Crossfade::start(const FrameBuffer& shown, uint32_t nowMs) {
  previous_ = shown.pixels();
  startedMs_ = nowMs;
}

void Crossfade::blend(FrameBuffer& frame, uint32_t nowMs) {
  if (previous_.empty()) {
    return;
  }
  const uint32_t passed = nowMs - startedMs_;
  if (passed >= kDurationMs) {
    std::vector<Rgb>().swap(previous_);  // The memory is wanted elsewhere.
    return;
  }
  frame.mix(previous_, static_cast<uint8_t>(255U - passed * 255U / kDurationMs));
}

}  // namespace lamp::effects
