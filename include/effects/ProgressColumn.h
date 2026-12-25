#pragma once

#include <stddef.h>

#include "FrameBuffer.h"

namespace lamp::effects {

// Fills the cylinder from the bottom up while something long is going on. With `total` 0 (the
// length is not known) a dot walks around the lowest ring instead.
void renderProgressColumn(FrameBuffer& frameBuffer, size_t done, size_t total);

}  // namespace lamp::effects
