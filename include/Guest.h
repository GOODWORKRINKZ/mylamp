#pragma once

#include <stdint.h>

#include <string>

#include "FrameBuffer.h"

class WebServer;

namespace lamp {

// A product built on this engine can bring a picture of its own: drawn in C++, with requests of
// its own. The lamp itself has none, see NoGuest.cpp.
class Guest {
 public:
  virtual ~Guest() = default;

  // Once, before the page is served; the guest adds its requests to the server.
  virtual void begin(WebServer& server) = 0;
  // From the main loop, whether the guest is on the screen or not.
  virtual void tick(uint32_t nowMs) = 0;

  // The guest is shown instead of the picture chosen on the page.
  virtual bool isOnScreen() const = 0;
  // True once after an explicit request for the screen, even if the guest was already selected.
  virtual bool takeScreenRequested() { return false; }
  virtual void draw(uint32_t nowMs, FrameBuffer& frame) = 0;
  // Somebody has chosen another picture.
  virtual void stepAside(uint32_t nowMs) = 0;

  // What /api/status says about the guest: a JSON object.
  virtual std::string statusJson() const = 0;
};

// Null when there is no guest.
Guest* guest();

}  // namespace lamp
