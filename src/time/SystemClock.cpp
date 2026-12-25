#include "time/SystemClock.h"

#include <sys/time.h>

#include <ctime>

namespace lamp::time {

int64_t SystemClock::now() const {
  return ::time(nullptr);
}

void SystemClock::set(int64_t epoch) {
  struct timeval moment = {};
  moment.tv_sec = static_cast<time_t>(epoch);
  // Whole seconds were rounded down somewhere on the way: the middle is the best guess.
  moment.tv_usec = 500000;
  settimeofday(&moment, nullptr);
}

}  // namespace lamp::time
