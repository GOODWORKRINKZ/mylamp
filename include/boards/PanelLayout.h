#pragma once

#include <stdint.h>

namespace lamp {

// How one panel lies on the logical canvas.
struct PanelLayout {
  uint8_t logicalOffsetY;  // Panel's Y offset in logical space
  bool serpentine;
  bool reverseX;
  bool reverseY;
};

}  // namespace lamp
