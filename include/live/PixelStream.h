#pragma once

#include <stddef.h>
#include <stdint.h>

#include "AppConfig.h"
#include "FrameBuffer.h"
#include "ScratchBuffer.h"

namespace lamp::live {

// Pictures that somebody else draws and sends over the network frame by frame, in DDP: the
// protocol WLED, xLights and LedFx speak. A frame is 32 × 16 pixels of RGB, row by row from the
// top; it comes in as many packets as it takes, and the last of them is marked.
class PixelStream {
 public:
  static constexpr uint16_t kPort = 4048;
  // What fits into one packet of a home network.
  static constexpr size_t kPacketBytes = 1472;
  static constexpr size_t kFrameBytes = static_cast<size_t>(lamp::config::kPixelCount) * 3U;
  // Nothing for this long, and the lamp goes back to its own picture.
  static constexpr uint32_t kSilenceMs = 2500;

  // Takes one packet. What is not a part of a frame is ignored; a marked packet without pixels
  // says that there will be no more of them.
  void take(const uint8_t* packet, size_t size, uint32_t nowMs);

  // Somebody has chosen another picture on the lamp: whoever is sending is not listened to until
  // he falls silent.
  void refuse(uint32_t nowMs);

  bool isOn(uint32_t nowMs) const;

  // Frames come 20-30 times a second and not evenly, the lamp shows more: one melts into the
  // next for as long as it takes to come.
  void draw(uint32_t nowMs, FrameBuffer& frame) const;

  // Gives the memory back once the stream is over.
  void tidy(uint32_t nowMs);

 private:
  // Three frames of the canvas. Without room for them the lamp keeps its own picture: a packet
  // from the network must not restart it.
  bool reserveFrames();
  void show(uint32_t nowMs);
  uint32_t progress(uint32_t nowMs) const;

  ScratchBuffer<uint8_t> incoming_;  // without memory while nobody is sending
  ScratchBuffer<uint8_t> from_;
  ScratchBuffer<uint8_t> to_;
  uint32_t shownMs_ = 0;     // when the last frame was complete
  uint32_t heardMs_ = 0;     // when the last packet came
  uint32_t intervalMs_ = 0;  // between the last two frames
  bool on_ = false;
  bool refused_ = false;
};

}  // namespace lamp::live
