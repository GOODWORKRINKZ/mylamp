#pragma once

#include <stdint.h>

namespace lamp::update {

enum class BootVerdict {
  kNone,      // nothing to decide, or not yet
  kKeep,      // the new firmware works
  kRollBack,  // the lamp cannot be reached with it
};

// Decides the fate of a firmware that was installed over the air. A crash needs no decision: the
// bootloader itself drops an image that restarted while on probation. What is left is a firmware
// that runs but cannot be reached - nobody would ever be able to replace it without a cable.
class BootHealth {
 public:
  static constexpr uint32_t kProvingTimeMs = 30UL * 1000UL;
  // Longer than a router takes to come back after a power cut.
  static constexpr uint32_t kPatienceMs = 10UL * 60UL * 1000UL;

  explicit BootHealth(bool onProbation = false) : undecided_(onProbation) {}

  // `reachable`: the lamp is in the network its settings ask for. Every verdict is given once.
  BootVerdict observe(uint32_t uptimeMs, bool reachable);

 private:
  bool undecided_;
};

}  // namespace lamp::update
