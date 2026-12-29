#pragma once

#include <stdint.h>

#include <string>
#include <vector>

#include "FrameBuffer.h"
#include "ScratchBuffer.h"
#include "live/runtime/CompiledProgram.h"

namespace lamp {

namespace effects {
class ClockOverlay;
}

namespace live::runtime {

struct ExecutionContext {
  float timeSeconds = 0.0f;
  float deltaSeconds = 0.0f;
  float temperatureC = 0.0f;
  float humidityPercent = 0.0f;
  // Clock overlay integration (Phase 7)
  const lamp::effects::ClockOverlay* clockOverlay = nullptr;
  std::string currentTime;
  uint32_t nowMs = 0;
  bool sensorAvailable = false;
};

class Executor {
 public:
  void render(const CompiledProgram& program, const ExecutionContext& context,
              lamp::FrameBuffer& frameBuffer) const;
  // Somebody else draws now. The next frame takes the memory again.
  void releaseScratch();

 private:
  // Accumulator cell for sub-pixel ("smooth") layers.
  struct SmoothCell {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float weight = 0.0f;         // total coverage from all sprite pixels
    float paletteWeight = 0.0f;  // part of `weight` that carries its own (palette) color
  };

  // Scratch buffers reused between frames to avoid per-frame heap churn.
  mutable std::vector<float> values_;         // frame pass: every node, evaluated in float
  mutable std::vector<int32_t> fixedValues_;  // Q20.12 values used by per-pixel shading
  mutable lamp::ScratchBuffer<int32_t> xCache_;  // per-column values of x-only shading nodes
  mutable lamp::ScratchBuffer<int32_t> yCache_;  // per-row values of y-only shading nodes
  // The cells around one smooth layer, not the whole canvas: 64 × 64 of them would be 80 KB.
  mutable lamp::ScratchBuffer<SmoothCell> smoothCells_;
  bool prepareSmoothCells(size_t count) const;
  // Count rendered frames rather than milliseconds: offline playback may render at a fixed time.
  static constexpr unsigned kRetryFrames = 16;
  mutable unsigned retryInFrames_ = 0;
  mutable size_t smallestRefusal_ = 0;
};

}  // namespace live::runtime
}  // namespace lamp
