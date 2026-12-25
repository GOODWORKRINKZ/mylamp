#pragma once

#include <stdint.h>

#include <string>

namespace lamp::web {

struct PowerStatus {
  bool on = true;
  uint32_t offInSeconds = 0;  // 0: the lamp does not go out by itself
};

struct PowerRequest {
  enum class Kind : uint8_t {
    kInvalid,
    kOn,
    kOff,
    kToggle,
    kOffIn,  // `minutes`; 0 calls the timer off
  };

  Kind kind = Kind::kInvalid;
  uint32_t minutes = 0;
};

static constexpr uint32_t kMaxOffInMinutes = 12U * 60U;

// The two fields of the form: `on` is 1, 0 or toggle, `offInMinutes` a number. One of them is
// enough; with both the timer counts, since it switches the lamp on as well.
PowerRequest parsePowerRequest(const std::string& on, const std::string& offInMinutes);

std::string buildPowerJson(const PowerStatus& status);

}  // namespace lamp::web
