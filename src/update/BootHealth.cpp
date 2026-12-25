#include "update/BootHealth.h"

namespace lamp::update {

BootVerdict BootHealth::observe(uint32_t uptimeMs, bool reachable) {
  if (!undecided_) {
    return BootVerdict::kNone;
  }

  if (reachable && uptimeMs >= kProvingTimeMs) {
    undecided_ = false;
    return BootVerdict::kKeep;
  }

  if (!reachable && uptimeMs >= kPatienceMs) {
    undecided_ = false;
    return BootVerdict::kRollBack;
  }

  return BootVerdict::kNone;
}

}  // namespace lamp::update
