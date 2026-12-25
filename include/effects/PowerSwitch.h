#pragma once

#include <stdint.h>

namespace lamp::effects {

// The lamp is switched on and off smoothly, at once or by a timer. The picture stays chosen while
// it is off.
class PowerSwitch {
 public:
  static constexpr uint32_t kFadeMs = 700;
  // By the timer the light goes out over the last minute, or over half of a shorter time.
  static constexpr uint32_t kTimerFadeMs = 60UL * 1000UL;

  void turnOn(uint32_t nowMs);
  void turnOff(uint32_t nowMs);
  // Stays on for `ms` more; 0 calls the timer off.
  void turnOffIn(uint32_t ms, uint32_t nowMs);

  // From the main loop.
  void tick(uint32_t nowMs);

  // What was asked for: off while the light is still fading.
  bool isOn() const;
  // Nothing is shining.
  bool isDark() const;
  // Before the timer switches the lamp off; 0 without a timer.
  uint32_t leftMs(uint32_t nowMs) const;
  // The brightness the lamp shines with now. To the eye the light changes evenly.
  uint8_t dimmed(uint8_t brightness) const;

 private:
  static constexpr uint8_t kFull = 255;

  void fadeTo(uint8_t level, uint32_t durationMs, uint32_t nowMs);
  uint8_t levelAt(uint32_t nowMs) const;

  bool on_ = true;
  uint8_t level_ = kFull;
  uint8_t from_ = kFull;
  uint8_t to_ = kFull;
  uint32_t fadeSinceMs_ = 0;
  uint32_t fadeMs_ = 0;
  uint32_t timerSinceMs_ = 0;
  uint32_t timerMs_ = 0;  // 0: no timer
};

}  // namespace lamp::effects
