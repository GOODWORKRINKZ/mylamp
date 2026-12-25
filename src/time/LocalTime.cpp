#include "time/LocalTime.h"

#include <cstdlib>
#include <ctime>

namespace lamp::time {

namespace {

// The page offers the same list: frontend/src/ui/clockMessages.ts.
constexpr const char* kTimezones[] = {
    "UTC0",
    "EET-2",   // Kaliningrad
    "MSK-3",   // Moscow
    "SAMT-4",  // Samara
    "YEKT-5",  // Yekaterinburg
    "OMST-6",  // Omsk
    "KRAT-7",  // Krasnoyarsk
    "IRKT-8",  // Irkutsk
    "YAKT-9",  // Yakutsk
    "VLAT-10",  // Vladivostok
    "MAGT-11",  // Magadan
    "PETT-12",  // Kamchatka
    "CET-1CEST,M3.5.0,M10.5.0/3",
    "EET-2EEST,M3.5.0/3,M10.5.0/4",
    "EST5EDT,M3.2.0/2,M11.1.0/2",
    "PST8PDT,M3.2.0/2,M11.1.0/2",
};

}  // namespace

bool isKnownTimezone(const std::string& rule) {
  for (const char* known : kTimezones) {
    if (rule == known) {
      return true;
    }
  }
  return false;
}

void useTimezone(const std::string& rule) {
  setenv("TZ", rule.c_str(), 1);
  tzset();
}

std::string formatLocalTime(int64_t epoch) {
  const time_t moment = static_cast<time_t>(epoch);
  struct tm wall;
  localtime_r(&moment, &wall);
  char text[] = "HH:MM:SS";
  std::strftime(text, sizeof(text), "%H:%M:%S", &wall);
  return text;
}

}  // namespace lamp::time
