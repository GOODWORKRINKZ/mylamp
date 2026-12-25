#include "time/LampClock.h"

#include "time/LocalTime.h"

namespace lamp::time {

namespace {

// Doubling the pause more often than this changes nothing: the longest one is reached.
constexpr uint8_t kCountedFailures = 6;

uint32_t pauseAfter(uint8_t failures) {
  if (failures == 0) {
    return LampClock::kCheckIntervalMs;
  }
  const uint32_t pauseMs = LampClock::kFirstPauseMs << (failures - 1);
  if (pauseMs > LampClock::kLongestPauseMs) {
    return LampClock::kLongestPauseMs;
  }
  return pauseMs;
}

}  // namespace

const char* clockCheckToString(ClockCheck check) {
  switch (check) {
    case ClockCheck::kOffline:
      return "offline";
    case ClockCheck::kAsking:
      return "asking";
    case ClockCheck::kSynced:
      return "synced";
    case ClockCheck::kNoAnswer:
      return "no-answer";
  }
  return "";
}

void LampClock::setTimezone(const std::string& rule) {
  useTimezone(rule);
  shownSecond_ = 0;
  refreshText();
}

bool LampClock::tick(uint32_t nowMs, bool online) {
  // The network is back: whatever kept the last question from being answered may be over.
  if (online && !online_ && failures_ > 0) {
    askAtOnce_ = true;
  }
  online_ = online;

  takeAnswer(nowMs);
  if (online_ && !asking_ && isTimeToAsk(nowMs)) {
    asking_ = true;
    askAtOnce_ = false;
    source_.ask();
  }
  refreshText();

  const ClockCheck previous = reported_;
  reported_ = check();
  return reported_ != previous;
}

ClockCheck LampClock::check() const {
  if (!online_) {
    return ClockCheck::kOffline;
  }
  if (failures_ > 0) {
    return ClockCheck::kNoAnswer;
  }
  return checkedAt_ > 0 ? ClockCheck::kSynced : ClockCheck::kAsking;
}

int64_t LampClock::now() const {
  const int64_t epoch = systemClock_.now();
  return epoch >= kEarliestTime ? epoch : 0;
}

bool LampClock::isTimeToAsk(uint32_t nowMs) const {
  return askAtOnce_ || nowMs - answeredMs_ >= pauseAfter(failures_);
}

void LampClock::takeAnswer(uint32_t nowMs) {
  int64_t epoch = 0;
  if (!asking_ || !source_.takeAnswer(epoch)) {
    return;
  }
  asking_ = false;
  answeredMs_ = nowMs;

  if (epoch < kEarliestTime) {
    if (failures_ < kCountedFailures) {
      ++failures_;
    }
    return;
  }

  failures_ = 0;
  checkedAt_ = epoch;
  // An answer is good to a second; correcting less than that would only make the digits jump.
  const int64_t error = epoch - systemClock_.now();
  if (error > 1 || error < -1) {
    systemClock_.set(epoch);
  }
}

void LampClock::refreshText() {
  const int64_t second = now();
  if (second == shownSecond_) {
    return;
  }
  shownSecond_ = second;
  text_ = second > 0 ? formatLocalTime(second) : std::string();
}

}  // namespace lamp::time
