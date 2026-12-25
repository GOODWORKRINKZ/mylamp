#pragma once

#include <stdint.h>

namespace lamp::time {

// The clock inside the lamp, seconds since 1970, UTC.
class ISystemClock {
 public:
  virtual ~ISystemClock() = default;

  virtual int64_t now() const = 0;
  virtual void set(int64_t epoch) = 0;
};

}  // namespace lamp::time
