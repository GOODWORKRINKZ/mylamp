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
constexpr float kDarkPixelWatts = 0.005f;
constexpr float kProcessorWatts = 0.4f;

// Pressure of saturated water vapour, the Magnus formula, hPa.
float saturationPressure(float temperatureC) {
  return 6.112f * expf(17.62f * temperatureC / (243.12f + temperatureC));
}

}  // namespace

float wattsOf(const FrameBuffer& frame, uint8_t brightness) {
  uint32_t red = 0;
  uint32_t green = 0;
  uint32_t blue = 0;
  for (const Rgb& pixel : frame.pixels()) {
    red += pixel.r;
    green += pixel.g;
    blue += pixel.b;
  }
  const float litWatts = (red * kRedWatts + green * kGreenWatts + blue * kBlueWatts) / 255.0f;
  return kProcessorWatts + frame.size() * kDarkPixelWatts + litWatts * brightness / 255.0f;
}

Warmth::Warmth(bool startsWarm) : weightMs_(startsWarm ? 0 : config::kWarmthSettlesMs) {}

void Warmth::add(float watts, uint32_t elapsedMs) {
  if (elapsedMs == 0) {
    return;
  }
  weightMs_ = std::min(weightMs_ + elapsedMs, config::kWarmthSettlesMs);
  watts_ += (watts - watts_) * std::min(1.0f, static_cast<float>(elapsedMs) / weightMs_);
}

float Warmth::watts() const {
  return watts_;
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
