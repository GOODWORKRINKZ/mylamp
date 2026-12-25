#pragma once

#include <stdint.h>

namespace lamp::time {

// Someone outside who knows the time. The answer comes later: a question never holds the picture.
class ITimeSource {
 public:
  virtual ~ITimeSource() = default;

  virtual void ask() = 0;
  // Returns true once for every question. `epoch` (seconds since 1970, UTC) is 0 when nobody
  // has answered.
  virtual bool takeAnswer(int64_t& epoch) = 0;
};

}  // namespace lamp::time
