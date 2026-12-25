#pragma once

#include <string>

namespace lamp::time {

struct ClockSettings {
  bool enabled = true;
  bool showCachedTimeWhenOffline = true;
  std::string timezone = "UTC0";
};

struct PlannedTimeState {
  bool ntpSyncEnabled = false;
  bool clockOverlayVisible = false;
  bool usingCachedTime = false;
  std::string statusLine;
};

class TimePlanner {
 public:
  // `online`: the lamp is in a network that may lead to the internet.
  PlannedTimeState plan(const ClockSettings& settings, bool online, bool hasCachedTime) const;
};

}  // namespace lamp::time
