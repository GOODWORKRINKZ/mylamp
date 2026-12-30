#pragma once

#include <stddef.h>
#include <stdint.h>

// Panels, pins and names belong to a board, and the lamp is the first of them. A product with
// other panels takes this engine and brings its own: -D APP_BOARD_PROFILE='"MyBoard.h"'.
#ifdef APP_BOARD_PROFILE
#include APP_BOARD_PROFILE
#else
#include "boards/CylinderC3.h"
#endif

namespace lamp::config {

static constexpr uint8_t kPanelCount = sizeof(kPanels) / sizeof(kPanels[0]);
// X goes down the canvas, Y goes along it.
static constexpr uint8_t kLogicalWidth = kPanelWidth;
static constexpr uint8_t kLogicalHeight = kPanelHeight * kPanelCount;
static constexpr uint16_t kPixelCount = kLogicalWidth * kLogicalHeight;

static constexpr uint16_t kI2cTimeoutMs = 100;

static constexpr char kAccessPointPassword[] = "12345678";
static constexpr char kTimeZone[] = "UTC0";

static constexpr uint32_t kWiFiTickIntervalMs = 250;
// The answer to "save" has to reach the browser before the lamp leaves the network.
static constexpr uint32_t kNetworkChangeDelayMs = 500;
static constexpr uint32_t kSensorRefreshIntervalMs = 5000;
static constexpr uint8_t kSensorStaleReadLimit = 12;

// How the lamp warms its own sensor, see sensors/RoomAir.h. A lamp has been watched for two hours
// and a half, once a minute, while its pictures took from 2 to 11 W: its body warms up in twenty
// minutes, and a watt of light is half a degree. The warmth at rest is a guess for a room of about
// 23 degrees, until a real thermometer has been asked.
static constexpr uint32_t kWarmthSettlesMs = 20UL * 60UL * 1000UL;
static constexpr float kDegreesPerLightWatt = 0.5f;
static constexpr float kWarmthAtRestC = 10.0f;

// The loop task is restarted together with the lamp when it gives no sign of life for this
// long. The slowest honest step is opening an HTTPS connection with a redirect on a bad link:
// name lookup, connection, handshake and answer, all twice, take up to 90 s.
static constexpr uint32_t kLoopWatchdogSeconds = 120;
// Checking a chain of certificates goes deep; the default of 8 KB leaves too little.
static constexpr uint32_t kLoopStackBytes = 12 * 1024;
static constexpr uint32_t kProgressFrameIntervalMs = 250;
static constexpr size_t kLogBufferBytes = 1024;

// Live DSL safety limits: maximum syntactic nesting (parentheses / function calls)
// inside one expression. Keeps the recursive-descent parser within the loop task stack.
static constexpr int16_t kMaxExpressionDepth = 32;
// The longest request with an effect in it. Taking it apart needs about four such rooms at
// once, and the lamp has some 140 KB free.
static constexpr size_t kMaxProgramRequestBytes = 20 * 1024;

// The piece of the heap that pictures leave to the network. Measured on an ESP32 with a canvas of
// 64×64: with 21 KB in one piece a picture sent to the screen is taken, with 17 KB it is refused,
// and with next to nothing the chip falls out of the network altogether.
static constexpr size_t kNetworkRoomBytes = 20 * 1024;

// Frame rate cap (~62.5 FPS target, ~125 FPS absolute floor)
static constexpr uint32_t kTargetFrameTimeUs = 16000;
static constexpr uint32_t kMinFrameTimeUs = 8000;
static constexpr uint32_t kFpsIntervalMs = 1000;

// A typical DDP payload carries 480 RGB pixels. Drain at most four such frames per loop.
// This is a fairness limit, not a promise that the UDP socket can buffer an entire burst.
static constexpr int kStreamPacketsPerLoop = 4 * ((kPixelCount + 479) / 480);
// A frame of a large canvas is more packets than the network stack keeps (six), and senders put
// them all on the air at once. So the loop stands at the door while a stream is on, but not longer
// than this in one go: the page and the face are served in between.
static constexpr uint32_t kStreamPatienceMs = 30;

// While the lamp is off: how often the panels are told so, and how long the loop rests.
static constexpr uint32_t kDarkFrameIntervalMs = 1000;
static constexpr uint32_t kDarkPauseMs = 5;

}  // namespace lamp::config
