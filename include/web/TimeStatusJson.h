#pragma once

#include <stdint.h>

#include <string>

namespace lamp::web {

struct TimeStatusSnapshot {
  std::string currentTime;  // "HH:MM:SS" in `timezone`; empty until the time is known
  std::string timezone;
  int64_t epoch = 0;       // seconds since 1970, UTC; 0 until the time is known
  std::string syncStatus;  // offline | asking | synced | no-answer
  int64_t syncedAt = 0;    // the last answer, seconds since 1970; 0 if none since the start
};

std::string buildTimeStatusJson(const TimeStatusSnapshot& snapshot);

}  // namespace lamp::web
