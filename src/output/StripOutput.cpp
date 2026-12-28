#include "output/LightOutput.h"

#include <FastLED.h>

#include "AppConfig.h"

namespace lamp::output {

namespace {

CRGB leds[config::kPixelCount];

}  // namespace

void begin() {
  FastLED.addLeds<WS2812B, config::kLedDataPin, GRB>(leds, config::kPixelCount);
}

void show(const FrameBuffer& frame, uint8_t brightness) {
  for (uint16_t i = 0; i < config::kPixelCount; ++i) {
    const Rgb pixel = frame.pixelAtIndex(i);
    leds[i] = CRGB(pixel.r, pixel.g, pixel.b);
  }
  FastLED.setBrightness(brightness);
  FastLED.show();
}

}  // namespace lamp::output
