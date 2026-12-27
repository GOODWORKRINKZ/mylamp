#pragma once

#include <stddef.h>
#include <stdint.h>

namespace lamp::config {

// ═══════════════════════════════════════════════════════════════════════════
//  Физическая раскладка LED-панелей
// ═══════════════════════════════════════════════════════════════════════════
//
//  Две панели 16×16, рядом друг с другом, скручены в цилиндр.
//  Панель 0 → первая на линии данных, панель 1 → вторая.
//
//  Логическая система координат (после XY-swap):
//    X = 0..15   — высота цилиндра (вдоль оси), НЕ зациклена
//    Y = 0..31   — окружность цилиндра, ЗАЦИКЛЕНА (y=0 сосед y=31)
//
//  Чтобы изменить раскладку — правь MatrixLayout.cpp (PanelLayout).
//  Чтобы поменять оси местами — правь kLogicalWidth/Height и
//  renderSpritePixel() в Executor.cpp.

static constexpr uint8_t kPanelWidth = 16;
static constexpr uint8_t kPanelHeight = 16;
static constexpr uint8_t kPanelCount = 2;
static constexpr uint8_t kLogicalWidth = kPanelWidth;              // X = высота (16)
static constexpr uint8_t kLogicalHeight = kPanelHeight * kPanelCount;  // Y = окружность (32)
static constexpr uint16_t kPixelCount = kLogicalWidth * kLogicalHeight;

static constexpr uint8_t kLedDataPin = 2;
static constexpr uint8_t kI2cSdaPin = 8;
static constexpr uint8_t kI2cSclPin = 9;
static constexpr uint16_t kI2cTimeoutMs = 100;

static constexpr uint8_t kDefaultBrightness = 32;
static constexpr uint8_t kMaxBrightness = 96;

static constexpr char kAccessPointPrefix[] = "MYLAMP";
static constexpr char kAccessPointPassword[] = "12345678";
static constexpr char kHostName[] = "mylamp";  // http://mylamp.local
static constexpr char kTimeZone[] = "UTC0";

static constexpr uint32_t kWiFiTickIntervalMs = 250;
// The answer to "save" has to reach the browser before the lamp leaves the network.
static constexpr uint32_t kNetworkChangeDelayMs = 500;
static constexpr uint32_t kSensorRefreshIntervalMs = 5000;
static constexpr uint8_t kSensorStaleReadLimit = 12;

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

// Frame rate cap (~62.5 FPS target, ~125 FPS absolute floor)
static constexpr uint32_t kTargetFrameTimeUs = 16000;
static constexpr uint32_t kMinFrameTimeUs = 8000;
static constexpr uint32_t kFpsIntervalMs = 1000;

// How many packets with somebody else's frames are taken before the lamp draws again: a frame
// is two of them, and whoever sends too much has to wait like everybody.
static constexpr int kStreamPacketsPerLoop = 8;

// While the lamp is off: how often the panels are told so, and how long the loop rests.
static constexpr uint32_t kDarkFrameIntervalMs = 1000;
static constexpr uint32_t kDarkPauseMs = 5;

}  // namespace lamp::config
