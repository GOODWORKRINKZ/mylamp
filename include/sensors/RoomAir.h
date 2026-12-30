#pragma once

#include <stdint.h>

#include "FrameBuffer.h"

// The sensor is inside the lamp, and the lamp warms it by ten degrees and more. Here that warmth
// is taken off its readings.
namespace lamp::sensors {

struct Air {
  float temperatureC = 0.0f;
  float humidityPercent = 0.0f;  // relative
};

// What the light of this picture takes.
float lightWattsOf(const FrameBuffer& frame, uint8_t brightness);

// How much warmer the lamp makes its sensor. Most of it comes from the processor, which stands next
// to the sensor and never rests: a lamp with a dark picture is warm too. The light adds its own.
// The body of the lamp warms up and cools down slowly, so what counts is not the picture of this
// second but the average of the last kWarmthSettlesMs.
class Warmth {
 public:
  // After power-on the lamp is cold. After any other restart it is as warm as it was, and the
  // first pictures tell how warm.
  explicit Warmth(bool startsWarm = false);

  void add(float lightWatts, uint32_t elapsedMs);

  // `atRestC` is what a dark picture is worth once the lamp has warmed up.
  float warmerByC(float atRestC) const;
  // How much of its warmth the lamp has gained since it was switched on: from 0 to 1.
  float settled() const;

 private:
  uint32_t weightMs_;
  float settled_;
  float lightWatts_ = 0.0f;
};

// The same air without `warmthC` of the lamp. There is as much water in it, so the cooler it is,
// the higher its relative humidity.
Air airInRoom(const Air& inside, float warmthC);

}  // namespace lamp::sensors
