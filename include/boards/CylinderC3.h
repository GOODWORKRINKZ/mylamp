#pragma once

#include <stdint.h>

#include "boards/PanelLayout.h"

// The lamp itself: two 16 × 16 panels of WS2812B rolled into a cylinder, and an ESP32-C3.
//
// The logical canvas is turned on its side:
//   X = 0..15  goes along the axis of the cylinder, from the top down;
//   Y = 0..31  goes round it, and y = 31 is next to y = 0.
namespace lamp::config {

static constexpr uint8_t kPanelWidth = 16;
static constexpr uint8_t kPanelHeight = 16;
// In the order of the data line.
static constexpr PanelLayout kPanels[] = {
    {0, true, false, false},
    {kPanelHeight, true, false, false},
};
static constexpr bool kCanvasIsRound = true;
static constexpr bool kHasAmbientSensor = true;

static constexpr uint8_t kLedDataPin = 2;
static constexpr uint8_t kI2cSdaPin = 8;
static constexpr uint8_t kI2cSclPin = 9;

// How an image for the chip is marked, esp_chip_id_t.
static constexpr uint32_t kImageChipId = 5;  // ESP32-C3

static constexpr uint8_t kDefaultBrightness = 32;
static constexpr uint8_t kMaxBrightness = 96;

// The name of the project: firmware files are called by it.
static constexpr char kProductName[] = "mylamp";
static constexpr char kAccessPointPrefix[] = "MYLAMP";
static constexpr char kHostName[] = "mylamp";  // http://mylamp.local

}  // namespace lamp::config
