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

// What the lamp takes from the socket while it shows this picture.
float wattsOf(const FrameBuffer& frame, uint8_t brightness);

// The body of the lamp warms up and cools down slowly: what counts is not the picture of this
// second but the average of the last kWarmthSettlesMs.
class Warmth {
 public:
  // After power-on the lamp is cold. After any other restart it is as warm as it was, and the
  // first pictures tell how warm.
  explicit Warmth(bool startsWarm = false);

  void add(float watts, uint32_t elapsedMs);
  float watts() const;

 private:
  uint32_t weightMs_;
  float watts_ = 0.0f;
};

// The same air without `warmthC` of the lamp. There is as much water in it, so the cooler it is,
// the higher its relative humidity.
Air airInRoom(const Air& inside, float warmthC);

}  // namespace lamp::sensors
