#pragma once

#include <stdint.h>

#include <string>

#include "FrameBuffer.h"
#include "live/runtime/CompiledProgram.h"

namespace lamp::effects {

class ClockOverlay {
 public:
  // Draws nothing while `currentTime` is empty: the time is not known yet.
  void render(const std::string& currentTime, lamp::FrameBuffer& frameBuffer, uint32_t nowMs,
              float temperatureC, float humidityPercent, bool sensorAvailable,
              lamp::live::runtime::BlendMode blendMode = lamp::live::runtime::BlendMode::kNormal,
              float alpha = 1.0f) const;
};

}  // namespace lamp::effects