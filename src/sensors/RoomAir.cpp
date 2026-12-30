#include "sensors/RoomAir.h"

#include <math.h>

#include <algorithm>

#include "AppConfig.h"

namespace lamp::sensors {

namespace {

// A WS2812B at full brightness, the figures of FastLED's power_mgt.cpp.
constexpr float kRedWatts = 0.080f;
constexpr float kGreenWatts = 0.055f;
constexpr float kBlueWatts = 0.075f;

// Pressure of saturated water vapour, the Magnus formula, hPa.
float saturationPressure(float temperatureC) {
  return 6.112f * expf(17.62f * temperatureC / (243.12f + temperatureC));
}

}  // namespace

float lightWattsOf(const FrameBuffer& frame, uint8_t brightness) {
  uint32_t red = 0;
  uint32_t green = 0;
  uint32_t blue = 0;
  for (const Rgb& pixel : frame.pixels()) {
    red += pixel.r;
    green += pixel.g;
    blue += pixel.b;
  }
  const float atFullBrightness =
      (red * kRedWatts + green * kGreenWatts + blue * kBlueWatts) / 255.0f;
  return atFullBrightness * brightness / 255.0f;
}

Warmth::Warmth(bool startsWarm)
    : weightMs_(startsWarm ? 0 : config::kWarmthSettlesMs), settled_(startsWarm ? 1.0f : 0.0f) {}

void Warmth::add(float lightWatts, uint32_t elapsedMs) {
  if (elapsedMs == 0) {
    return;
  }
  weightMs_ = std::min(weightMs_ + elapsedMs, config::kWarmthSettlesMs);
  const float share = std::min(1.0f, static_cast<float>(elapsedMs) / weightMs_);
  settled_ += (1.0f - settled_) * share;
  lightWatts_ += (lightWatts - lightWatts_) * share;
}

float Warmth::warmerByC(float atRestC) const {
  return settled_ * atRestC + lightWatts_ * config::kDegreesPerLightWatt;
}

float Warmth::settled() const {
  return settled_;
}

Air airInRoom(const Air& inside, float warmthC) {
  Air room;
  room.temperatureC = inside.temperatureC - warmthC;
  room.humidityPercent =
      std::min(100.0f, inside.humidityPercent * saturationPressure(inside.temperatureC) /
                           saturationPressure(room.temperatureC));
  return room;
}

}  // namespace lamp::sensors
