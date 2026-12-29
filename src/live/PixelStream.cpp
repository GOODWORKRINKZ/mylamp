#include "live/PixelStream.h"

#include <string.h>

#include <algorithm>

namespace lamp::live {

namespace {

constexpr size_t kHeaderBytes = 10;
constexpr size_t kTimecodeBytes = 4;

// The first byte: two bits of version, then what kind of packet it is.
constexpr uint8_t kVersionMask = 0xC0;
constexpr uint8_t kVersion1 = 0x40;
constexpr uint8_t kHasTimecode = 0x10;
constexpr uint8_t kNotPixels = 0x0E;  // stored picture, reply, query
constexpr uint8_t kPush = 0x01;

// The third byte: how a pixel is written. Senders that have only RGB leave it empty or put 1.
constexpr uint8_t kUnknownType = 0x00;
constexpr uint8_t kOldRgbType = 0x01;
constexpr uint8_t kRgb888Type = 0x0B;

// The fourth: whom it is for. 1 is the lights themselves, 255 is everybody.
constexpr uint8_t kLights = 1;
constexpr uint8_t kEverybody = 255;

constexpr uint32_t kShortestMeltMs = 8;
constexpr uint32_t kLongestMeltMs = 200;

uint32_t readBigEndian(const uint8_t* bytes, size_t count) {
  uint32_t value = 0;
  for (size_t i = 0; i < count; ++i) value = (value << 8) | bytes[i];
  return value;
}

}  // namespace

bool PixelStream::take(const uint8_t* packet, size_t size, uint32_t nowMs, FrameBuffer& canvas) {
  if (size < kHeaderBytes || (packet[0] & kVersionMask) != kVersion1 || (packet[0] & kNotPixels) != 0) return false;
  if (packet[2] != kUnknownType && packet[2] != kOldRgbType && packet[2] != kRgb888Type) return false;
  if (packet[3] != kLights && packet[3] != kEverybody) return false;

  const bool wasSilent = nowMs - heardMs_ >= kSilenceMs;
  heardMs_ = nowMs;
  if (refused_) {
    if (!wasSilent) return false;
    refused_ = false;
  }

  const size_t header = kHeaderBytes + ((packet[0] & kHasTimecode) != 0 ? kTimecodeBytes : 0U);
  const size_t offset = readBigEndian(packet + 4, 4);
  const size_t declared = readBigEndian(packet + 8, 2);
  const bool push = (packet[0] & kPush) != 0;
  if (declared == 0) {
    if (push) on_ = beginning_ = fresh_ = false;
    return false;
  }
  if (size <= header || offset >= kFrameBytes) return false;
  const size_t length = std::min({declared, size - header, kFrameBytes - offset});

  if (kMelts) {
    if (!reserveFrames()) return false;
    memcpy(incoming_.data() + offset, packet + header, length);
    if (push) show(nowMs);
    return false;
  }

  if (!holds(nowMs)) {
    canvas.clear();  // What is not sent stays dark: the previous picture must not look through.
    beginning_ = true;
    beganMs_ = nowMs;
  }
  canvas.paste(packet + header, length, offset);
  if (push) {
    beginning_ = false;
    on_ = fresh_ = true;
    shownMs_ = nowMs;
  }
  return push;
}

bool PixelStream::reserveFrames() {
  if (incoming_.reserveForLong(kFrameBytes) && from_.reserveForLong(kFrameBytes) && to_.reserveForLong(kFrameBytes)) return true;
  incoming_.release();
  from_.release();
  to_.release();
  return false;
}

void PixelStream::show(uint32_t nowMs) {
  if (!isOn(nowMs)) {
    memcpy(from_.data(), incoming_.data(), kFrameBytes);
    intervalMs_ = 0;
  } else {
    // What the lamp shows at this moment is where the way to the new frame begins.
    const uint32_t done = progress(nowMs);
    for (size_t i = 0; i < kFrameBytes; ++i) {
      from_[i] = static_cast<uint8_t>(from_[i] + ((static_cast<int32_t>(to_[i]) - from_[i]) * static_cast<int32_t>(done)) / 256);
    }
    intervalMs_ = std::min(kLongestMeltMs, std::max(kShortestMeltMs, nowMs - shownMs_));
  }
  memcpy(to_.data(), incoming_.data(), kFrameBytes);
  shownMs_ = nowMs;
  on_ = true;
}

void PixelStream::refuse(uint32_t nowMs) {
  if (!holds(nowMs)) return;
  refused_ = true;
  on_ = beginning_ = fresh_ = false;
}

bool PixelStream::isOn(uint32_t nowMs) const {
  return on_ && nowMs - shownMs_ < kSilenceMs;
}

bool PixelStream::holds(uint32_t nowMs) const {
  return isOn(nowMs) || beginning_;
}

// How far the last frame has replaced the one before it, 0..256.
uint32_t PixelStream::progress(uint32_t nowMs) const {
  const uint32_t passed = nowMs - shownMs_;
  return passed >= intervalMs_ ? 256U : passed * 256U / intervalMs_;
}

bool PixelStream::draw(uint32_t nowMs, FrameBuffer& frame) {
  if (!kMelts) {
    const bool isNew = fresh_;
    fresh_ = false;
    return isNew;
  }
  const int32_t done = static_cast<int32_t>(progress(nowMs));
  size_t at = 0;
  for (int16_t row = 0; row < lamp::config::kLogicalWidth; ++row) {
    for (int16_t column = 0; column < lamp::config::kLogicalHeight; ++column) {
      uint8_t channels[3];
      for (uint8_t& channel : channels) {
        channel = static_cast<uint8_t>(from_[at] + ((static_cast<int32_t>(to_[at]) - from_[at]) * done) / 256);
        ++at;
      }
      frame.setPixel(row, column, lamp::Rgb{channels[0], channels[1], channels[2]});
    }
  }
  return true;
}

void PixelStream::tidy(uint32_t nowMs) {
  if (beginning_ && nowMs - beganMs_ >= kFirstFrameMs) refuse(nowMs);
  if (incoming_.capacity() == 0 || isOn(nowMs) || nowMs - heardMs_ < kSilenceMs) return;
  on_ = false;
  incoming_.release();
  from_.release();
  to_.release();
}

}  // namespace lamp::live
