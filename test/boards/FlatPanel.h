#pragma once

#include <stdint.h>

#include "boards/PanelLayout.h"

// Not a lamp at all: one flat panel of 64 × 64. The engine has to work on it as well.
namespace lamp::config {

static constexpr uint8_t kPanelWidth = 64;
static constexpr uint8_t kPanelHeight = 64;
static constexpr PanelLayout kPanels[] = {{0, false, false, false}};
static constexpr bool kCanvasIsRound = false;
static constexpr bool kHasAmbientSensor = false;

static constexpr uint32_t kImageChipId = 0;  // ESP32

static constexpr uint8_t kDefaultBrightness = 40;
static constexpr uint8_t kMaxBrightness = 200;

static constexpr char kProductName[] = "flatpanel";
static constexpr char kAccessPointPrefix[] = "FLATPANEL";
static constexpr char kHostName[] = "flatpanel";

}  // namespace lamp::config
