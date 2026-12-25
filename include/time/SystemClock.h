#pragma once

#include "time/ISystemClock.h"

namespace lamp::time {

// The clock of the chip. It goes on through a restart, but not through a loss of power.
class SystemClock : public ISystemClock {
 public:
  int64_t now() const override;
  void set(int64_t epoch) override;
};

}  // namespace lamp::time
