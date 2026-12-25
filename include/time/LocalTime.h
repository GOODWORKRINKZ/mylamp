#pragma once

#include <stdint.h>

#include <string>

namespace lamp::time {

// A timezone is a POSIX TZ rule with the summer time in it: "CET-1CEST,M3.5.0,M10.5.0/3".
bool isKnownTimezone(const std::string& rule);

// Makes formatLocalTime() count by this rule from now on.
void useTimezone(const std::string& rule);

// "HH:MM:SS", as a clock on the wall shows it.
std::string formatLocalTime(int64_t epoch);

}  // namespace lamp::time
