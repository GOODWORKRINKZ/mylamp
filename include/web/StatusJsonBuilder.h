#pragma once

#include <stdint.h>

#include <string>

#include "network/NetworkReport.h"
#include "web/PowerApi.h"

namespace lamp::web {

struct StatusSnapshot {
  std::string version;
  std::string channel;
  std::string board;
  std::string hardwareType;
  std::string guest;  // what the guest says about itself, JSON; empty without one
  std::string updateChannel;
  std::string updateState;
  std::string availableVersion;
  std::string updateError;
  PowerStatus power;
  network::NetworkReport network;
  std::string syncStatus;   // offline | asking | synced | no-answer
  std::string currentTime;  // "HH:MM:SS"; empty until the time is known
  std::string sensorStatus;
  bool sensorAvailable = false;
  float temperatureC = 0.0f;
  float temperatureOffsetC = 0.0f;  // what the lamp has added to the sensor, see sensors/RoomAir.h
  float humidityPercent = 0.0f;
  std::string activeEffect;
  std::string activePresetId;
  std::string activePresetName;
  bool autoplayEnabled = false;
  std::string activePlaylistId;
  bool streaming = false;  // somebody sends frames, see live/PixelStream.h
  std::string liveErrorSummary;
  uint32_t fps = 0;
  uint32_t loopUs = 0;
  uint32_t frameTimeMinUs = 0;
  uint32_t frameTimeMaxUs = 0;
  uint32_t frameTimeAvgUs = 0;
  uint32_t uptimeSeconds = 0;
  std::string resetReason;  // power-on | software | panic | watchdog | brownout | ...
  uint32_t freeHeapBytes = 0;
  uint32_t minFreeHeapBytes = 0;       // lowest since boot
  uint32_t largestFreeBlockBytes = 0;  // TLS needs ~17 KB in one piece
  bool wifiRssiAvailable = false;
  int wifiRssiDbm = 0;
};

std::string buildStatusJson(const StatusSnapshot& snapshot);

}  // namespace lamp::web
