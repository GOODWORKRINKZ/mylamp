#pragma once

#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "AppConfig.h"
#include "MatrixLayout.h"

namespace lamp {

struct Rgb {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

class FrameBuffer {
 public:
  explicit FrameBuffer(const MatrixLayout& layout);

  void clear();
  void fill(Rgb color);
  /// Multiplies every channel by keep/255. keep=255 leaves the frame untouched,
  /// smaller values produce motion trails that decay to black.
  void fade(uint8_t keep);
  void setPixel(int16_t x, int16_t y, Rgb color);
  Rgb getPixel(int16_t x, int16_t y) const;
  Rgb pixelAtIndex(uint16_t index) const;
  uint16_t size() const;
  /// All pixels in the order of the data line, to be mixed into a later frame.
  const std::vector<Rgb>& pixels() const;
  /// Bytes of RGB as they come over the network: row by row from the top, the first of them being
  /// number `offset` of the frame. They may begin and end in the middle of a pixel.
  void paste(const uint8_t* rgb, size_t length, size_t offset);
  /// Puts share/255 of `other` over what is left of this frame.
  void mix(const std::vector<Rgb>& other, uint8_t share);
  void mix(const Rgb* other, size_t count, uint8_t share);

  // Shape primitives with horizontal wraparound.
  void fillRect(int16_t x, int16_t y, uint8_t w, uint8_t h, Rgb color);
  void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, Rgb color);
  void drawCircle(int16_t cx, int16_t cy, uint8_t r, Rgb color);

 private:
  const MatrixLayout& layout_;
  std::vector<Rgb> pixels_;
};

}  // namespace lamp
