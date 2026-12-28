#pragma once

#include <stdint.h>

#include "FrameBuffer.h"

// How a finished frame gets to the lights. The lamp has a strip of WS2812B, see StripOutput.cpp;
// a board with other panels is built with a file of its own instead of that one.
namespace lamp::output {

void begin();
void show(const FrameBuffer& frame, uint8_t brightness);

}  // namespace lamp::output
