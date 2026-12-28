#include "FrameBuffer.h"

#include <cstdlib>

namespace lamp {

namespace {

constexpr Rgb kBlack{0, 0, 0};

}  // namespace

FrameBuffer::FrameBuffer(const MatrixLayout& layout)
    : layout_(layout), pixels_(config::kPixelCount, kBlack) {}

void FrameBuffer::clear() {
  fill(kBlack);
}

void FrameBuffer::fill(Rgb color) {
  for (Rgb& pixel : pixels_) {
    pixel = color;
  }
}

void FrameBuffer::fade(uint8_t keep) {
  if (keep == 255U) {
    return;
  }
  if (keep == 0U) {
    clear();
    return;
  }
  const uint16_t factor = keep;
  for (Rgb& pixel : pixels_) {
    // Integer truncation guarantees dim pixels eventually reach 0.
    pixel.r = static_cast<uint8_t>((pixel.r * factor) / 255U);
    pixel.g = static_cast<uint8_t>((pixel.g * factor) / 255U);
    pixel.b = static_cast<uint8_t>((pixel.b * factor) / 255U);
  }
}

void FrameBuffer::setPixel(int16_t x, int16_t y, Rgb color) {
  const uint16_t index = layout_.toLinearIndex(x, y);
  if (index == MatrixLayout::kInvalidIndex || index >= pixels_.size()) {
    return;
  }

  pixels_[index] = color;
}

Rgb FrameBuffer::getPixel(int16_t x, int16_t y) const {
  const uint16_t index = layout_.toLinearIndex(x, y);
  return pixelAtIndex(index);
}

Rgb FrameBuffer::pixelAtIndex(uint16_t index) const {
  if (index >= pixels_.size()) {
    return kBlack;
  }

  return pixels_[index];
}

uint16_t FrameBuffer::size() const {
  return static_cast<uint16_t>(pixels_.size());
}

const std::vector<Rgb>& FrameBuffer::pixels() const {
  return pixels_;
}

void FrameBuffer::mix(const std::vector<Rgb>& other, uint8_t share) {
  mix(other.data(), other.size(), share);
}

void FrameBuffer::mix(const Rgb* other, size_t otherCount, uint8_t share) {
  const uint16_t own = 255U - share;
  const size_t count = otherCount < pixels_.size() ? otherCount : pixels_.size();
  for (size_t index = 0; index < count; ++index) {
    Rgb& pixel = pixels_[index];
    const Rgb& top = other[index];
    pixel.r = static_cast<uint8_t>((pixel.r * own + top.r * share) / 255U);
    pixel.g = static_cast<uint8_t>((pixel.g * own + top.g * share) / 255U);
    pixel.b = static_cast<uint8_t>((pixel.b * own + top.b * share) / 255U);
  }
}

void FrameBuffer::fillRect(int16_t x, int16_t y, uint8_t w, uint8_t h, Rgb color) {
  for (uint8_t dy = 0; dy < h; ++dy) {
    for (uint8_t dx = 0; dx < w; ++dx) {
      setPixel(x + dx, y + dy, color);
    }
  }
}

void FrameBuffer::drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, Rgb color) {
  // On a round canvas, choose the shorter direction around the circumference (Y axis).
  const int16_t h = static_cast<int16_t>(layout_.colCount());  // circumference
  int16_t rawDy = y1 - y0;
  int16_t wrapDy = rawDy;
  if (config::kCanvasIsRound) {
    if (rawDy > h / 2)       wrapDy = rawDy - h;
    else if (rawDy < -h / 2) wrapDy = rawDy + h;
  }

  int16_t dx = abs(x1 - x0);
  int16_t dy = -abs(wrapDy);
  int16_t sx = x0 < x1 ? 1 : -1;
  int16_t sy = wrapDy >= 0 ? 1 : -1;
  int16_t err = dx + dy;

  while (true) {
    setPixel(x0, y0, color);
    if (x0 == x1 && y0 == y1) break;
    int16_t e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void FrameBuffer::drawCircle(int16_t cx, int16_t cy, uint8_t r, Rgb color) {
  // Midpoint circle algorithm.
  int16_t f = 1 - r;
  int16_t dx = 0;
  int16_t dy = r;

  while (dx <= dy) {
    setPixel(cx + dx, cy + dy, color);
    setPixel(cx + dy, cy + dx, color);
    setPixel(cx - dx, cy + dy, color);
    setPixel(cx - dy, cy + dx, color);
    setPixel(cx + dx, cy - dy, color);
    setPixel(cx + dy, cy - dx, color);
    setPixel(cx - dx, cy - dy, color);
    setPixel(cx - dy, cy - dx, color);
    if (f >= 0) { --dy; f -= 2 * dy; }
    ++dx;
    f += 2 * dx;
  }
}

}  // namespace lamp
