#include "effects/PowerSwitch.h"

namespace lamp::effects {

void PowerSwitch::turnOn(uint32_t nowMs) {
  on_ = true;
  timerMs_ = 0;
  fadeTo(kFull, kFadeMs, nowMs);
}

void PowerSwitch::turnOff(uint32_t nowMs) {
  on_ = false;
  timerMs_ = 0;
  fadeTo(0, kFadeMs, nowMs);
}

void PowerSwitch::turnOffIn(uint32_t ms, uint32_t nowMs) {
  if (ms == 0 && timerMs_ == 0) {
    return;
  }
  turnOn(nowMs);
  timerSinceMs_ = nowMs;
  timerMs_ = ms;
}

void PowerSwitch::tick(uint32_t nowMs) {
  if (timerMs_ != 0) {
    const uint32_t left = leftMs(nowMs);
    const uint32_t goesOut = timerMs_ / 2 < kTimerFadeMs ? timerMs_ / 2 : kTimerFadeMs;
    if (left == 0) {
      on_ = false;
      timerMs_ = 0;
    } else if (left <= goesOut && to_ != 0) {
      fadeTo(0, left, nowMs);
    }
  }
  level_ = levelAt(nowMs);
}

bool PowerSwitch::isOn() const {
  return on_;
}

bool PowerSwitch::isDark() const {
  return level_ == 0 && to_ == 0;
}

uint32_t PowerSwitch::leftMs(uint32_t nowMs) const {
  const uint32_t passed = nowMs - timerSinceMs_;
  return passed < timerMs_ ? timerMs_ - passed : 0;
}

uint8_t PowerSwitch::dimmed(uint8_t brightness) const {
  constexpr uint32_t kWhole = static_cast<uint32_t>(kFull) * kFull;
  // Rounded up: a light that has not gone out yet does not look switched off.
  return static_cast<uint8_t>((brightness * static_cast<uint32_t>(level_) * level_ + kWhole - 1) /
                              kWhole);
}

void PowerSwitch::fadeTo(uint8_t level, uint32_t durationMs, uint32_t nowMs) {
  from_ = levelAt(nowMs);
  to_ = level;
  fadeSinceMs_ = nowMs;
  fadeMs_ = durationMs;
}

uint8_t PowerSwitch::levelAt(uint32_t nowMs) const {
  const uint32_t passed = nowMs - fadeSinceMs_;
  if (passed >= fadeMs_) {
    return to_;
  }
  const int32_t change = static_cast<int32_t>(to_) - from_;
  return static_cast<uint8_t>(from_ + change * static_cast<int32_t>(passed) /
                                          static_cast<int32_t>(fadeMs_));
}

}  // namespace lamp::effects
