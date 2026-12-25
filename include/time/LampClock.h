#pragma once

#include <stdint.h>

#include <string>

#include "time/ISystemClock.h"
#include "time/ITimeSource.h"

namespace lamp::time {

// How far the clock can be trusted.
enum class ClockCheck {
  kOffline,   // not in the home network: there is nobody to ask
  kAsking,    // waiting for the first answer
  kSynced,    // the last question was answered
  kNoAnswer,  // the last question was not; the clock runs on by itself, if it was ever set
};

const char* clockCheckToString(ClockCheck check);

// Knows what time it is and when to ask again. Once set, the clock needs no network to run.
class LampClock {
 public:
  // The clock of the chip drifts by a second or two in this time.
  static constexpr uint32_t kCheckIntervalMs = 60UL * 60UL * 1000UL;
  // After a question without an answer: 1, 2, 4, 8, 16 minutes, then every half an hour.
  static constexpr uint32_t kFirstPauseMs = 60UL * 1000UL;
  static constexpr uint32_t kLongestPauseMs = 30UL * 60UL * 1000UL;
  // 1 January 2026. An earlier date is a clock that was never set, or a server that errs.
  static constexpr int64_t kEarliestTime = 1767225600;

  LampClock(ITimeSource& source, ISystemClock& systemClock)
      : source_(source), systemClock_(systemClock) {}

  void setTimezone(const std::string& rule);
  // Returns true when check() differs from what the previous call left.
  bool tick(uint32_t nowMs, bool online);

  ClockCheck check() const;
  const std::string& text() const { return text_; }  // "HH:MM:SS", empty until the time is known
  int64_t now() const;                               // 0 until the time is known
  int64_t checkedAt() const { return checkedAt_; }   // 0 until an answer since the start

 private:
  bool isTimeToAsk(uint32_t nowMs) const;
  void takeAnswer(uint32_t nowMs);
  void refreshText();

  ITimeSource& source_;
  ISystemClock& systemClock_;
  std::string text_;
  int64_t shownSecond_ = 0;
  int64_t checkedAt_ = 0;
  ClockCheck reported_ = ClockCheck::kOffline;
  bool online_ = false;
  bool asking_ = false;
  bool askAtOnce_ = true;
  uint8_t failures_ = 0;
  uint32_t answeredMs_ = 0;
};

}  // namespace lamp::time
