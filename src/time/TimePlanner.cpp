#include "time/TimePlanner.h"

namespace lamp::time {

PlannedTimeState TimePlanner::plan(const ClockSettings& settings, bool online,
                                   bool hasCachedTime) const {
  PlannedTimeState state;

  if (!settings.enabled) {
    state.statusLine = "Clock: disabled";
    return state;
  }

  if (online) {
    state.ntpSyncEnabled = true;
    state.clockOverlayVisible = true;
    state.statusLine = "Clock: NTP";
    return state;
  }

  if (settings.showCachedTimeWhenOffline && hasCachedTime) {
    state.clockOverlayVisible = true;
    state.usingCachedTime = true;
    state.statusLine = "Clock: cached";
    return state;
  }

  state.statusLine = "Clock: unavailable";
  return state;
}

}  // namespace lamp::time
