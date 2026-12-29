#pragma once

#include <stddef.h>
#include <stdint.h>

#include "AppConfig.h"
#include "FrameBuffer.h"
#include "ScratchBuffer.h"

namespace lamp::live {

// Pictures that somebody else draws and sends over the network frame by frame, in DDP: the
// protocol WLED, xLights and LedFx speak. A frame is the whole canvas in RGB, row by row from the
// top; it comes in as many packets as it takes, and the last of them is marked.
//
// A small canvas has one frame melt into the next and pays for it with the memory of three. A
// large one has no such memory to spare: there the packets are written straight into the frame of
// the lamp, and the lights get it when all of it is here. Until then they keep the previous one.
class PixelStream {
 public:
  static constexpr uint16_t kPort = 4048;
  // What fits into one packet of a home network.
  static constexpr size_t kPacketBytes = 1472;
  static constexpr size_t kFrameBytes = static_cast<size_t>(lamp::config::kPixelCount) * 3U;
  static constexpr bool kMelts = kFrameBytes <= 4 * 1024;
  // Nothing for this long, and the lamp goes back to its own picture.
  static constexpr uint32_t kSilenceMs = 2500;
  // A large canvas stands still from the first packet on. Whoever has not finished a single frame
  // in this time is not listened to until he falls silent.
  static constexpr uint32_t kFirstFrameMs = 500;

  // Takes one packet. What is not a part of a frame is ignored; a marked packet without pixels
  // says that there will be no more of them. True when `canvas` has got a whole frame: it has to be
  // shown before the next packet is taken.
  bool take(const uint8_t* packet, size_t size, uint32_t nowMs, FrameBuffer& canvas);

  // Somebody has chosen another picture on the lamp: whoever is sending is not listened to until
  // he falls silent.
  void refuse(uint32_t nowMs);

  // The lights show what comes over the network.
  bool isOn(uint32_t nowMs) const;
  // Nobody else may draw: the canvas is the stream's, even if its first frame is not whole yet.
  bool holds(uint32_t nowMs) const;

  // Frames come 20-30 times a second and not evenly, the lamp shows more: one melts into the
  // next for as long as it takes to come. False when there is nothing new for the lights, which
  // is most of the time on a large canvas.
  bool draw(uint32_t nowMs, FrameBuffer& frame);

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
  uint32_t beganMs_ = 0;     // when the canvas was taken for the first frame
  bool on_ = false;
  bool refused_ = false;
  bool beginning_ = false;  // the first frame is on its way, straight into the canvas
  bool fresh_ = false;      // the canvas has a frame the lights have not got yet
};

}  // namespace lamp::live
