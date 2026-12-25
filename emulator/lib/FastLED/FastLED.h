#pragma once

#include <Arduino.h>
#include <stdint.h>

// Stands in for FastLED: QEMU has no RMT, and the real library waits for it forever. Only
// what the firmware calls is here; a frame takes as long as it takes to leave the real chip.

struct CRGB {
  CRGB() = default;
  CRGB(uint8_t red, uint8_t green, uint8_t blue) : r(red), g(green), b(blue) {}

  uint8_t r = 0;
  uint8_t g = 0;
  uint8_t b = 0;
};

enum EOrder { GRB };

template <uint8_t kPin, EOrder kOrder>
class WS2812B {};

class EmulatedLeds {
 public:
  template <template <uint8_t, EOrder> class Chipset, uint8_t kPin, EOrder kOrder>
  void addLeds(CRGB*, int count) {
    count_ = count;
  }

  void setBrightness(uint8_t) {}

  void show() {
#if EMULATOR_FREEZES
    // The third firmware that an update has to survive: it stops at the very first picture.
    while (true) {
      delay(1000);
    }
#endif
    delayMicroseconds(count_ * kPixelUs);
  }

 private:
  static constexpr uint32_t kPixelUs = 30;

  int count_ = 0;
};

static EmulatedLeds FastLED;
