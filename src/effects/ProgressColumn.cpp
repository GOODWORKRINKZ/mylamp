#include "effects/ProgressColumn.h"

#include <stdint.h>

namespace lamp::effects {

namespace {

constexpr Rgb kColor{0, 60, 160};
// How much has to be done for the walking dot to make one step.
constexpr size_t kStepLength = 4096;

size_t countLitPixels(size_t done, size_t total) {
  if (done >= total) {
    return config::kPixelCount;
  }
  return static_cast<size_t>(static_cast<uint64_t>(done) * config::kPixelCount / total);
}

}  // namespace

void renderProgressColumn(FrameBuffer& frameBuffer, size_t done, size_t total) {
  constexpr size_t kRing = config::kLogicalHeight;
  constexpr int16_t kLowestRow = config::kLogicalWidth - 1;

  frameBuffer.clear();
  if (total == 0) {
    frameBuffer.setPixel(kLowestRow, static_cast<int16_t>(done / kStepLength % kRing), kColor);
    return;
  }

  const size_t lit = countLitPixels(done, total);
  for (size_t index = 0; index < lit; ++index) {
    frameBuffer.setPixel(static_cast<int16_t>(kLowestRow - index / kRing),
                         static_cast<int16_t>(index % kRing), kColor);
  }
}

}  // namespace lamp::effects
