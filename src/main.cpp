#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_task_wdt.h>

#include "AppConfig.h"
#include "BuildInfo.h"
#include "FrameBuffer.h"
#include "Guest.h"
#include "MatrixLayout.h"
#include "effects/AlternatingColumnsEffect.h"
#include "effects/ClockOverlay.h"
#include "effects/Crossfade.h"
#include "effects/EffectContext.h"
#include "effects/EffectRegistry.h"
#include "effects/PowerSwitch.h"
#include "effects/ProgressColumn.h"
#include "effects/SolidColorEffect.h"
#include "embedded_resources.h"
#include "live/PictureMemory.h"
#include "live/PixelStream.h"
#include "live/PlaylistRepository.h"
#include "live/runtime/LiveProgramService.h"
#include "live/runtime/PlaylistScheduler.h"
#include "network/ArduinoWiFiAdapter.h"
#include "network/InternetLink.h"
#include "network/LampAnnouncement.h"
#include "network/NetworkReport.h"
#include "network/StreamSocket.h"
#include "network/WiFiSupervisor.h"
#include "output/LightOutput.h"
#include "live/runtime/RuntimeContext.h"
#include "live/PresetRepository.h"
#include "sensors/Aht30Source.h"
#include "sensors/ISensorSource.h"
#include "sensors/RoomAir.h"
#include "sensors/SensorRuntimeService.h"
#include "sensors/WireBus.h"
#include "settings/AppSettings.h"
#include "settings/AppSettingsPersistence.h"
#include "settings/PreferencesSettingsBackend.h"
#include "settings/SettingsAccess.h"
#include "storage/ContentPaths.h"
#include "storage/LittleFsFileStore.h"
#include "storage/StorageBootstrap.h"
#include "time/HttpTimeSource.h"
#include "time/LampClock.h"
#include "time/SystemClock.h"
#include "update/ArduinoGitHubReleaseSource.h"
#include "update/BootHealth.h"
#include "update/Esp32FirmwareInstaller.h"
#include "update/FirmwareImageWriter.h"
#include "update/FirmwareUpdateService.h"
#include "update/FirmwareUploadSession.h"
#include "update/RunningImage.h"
#include "web/LampWebServer.h"
#include "web/StatusJsonBuilder.h"
#include "web/TimeStatusJson.h"

SET_LOOP_TASK_STACK_SIZE(lamp::config::kLoopStackBytes);

namespace {

constexpr const char* kFireplaceSource =
  "effect \"fireplace\"\n"
  "\n"
  "sprite px {\n"
  "  bitmap \"\"\"\n"
  "##\n"
  "  \"\"\"\n"
  "}\n"
  "\n"
  "layer g {\n"
  "  use px\n"
  "  color hsv(t * 10 + sin(y * 0.2) * 40 + x * 4, 0.9, 0.12 + sin(t * 0.6 + x * 0.3) * 0.08)\n"
  "  x = 0\n"
  "  y = 0\n"
  "  scale = 16\n"
  "  visible = 1\n"
  "}\n";

lamp::MatrixLayout g_layout;
lamp::FrameBuffer g_frameBuffer(g_layout);
lamp::effects::SolidColorEffect g_bootEffect(lamp::Rgb{40, 15, 0}, "boot-solid");
lamp::effects::ClockOverlay g_clockOverlay;
lamp::effects::EffectRegistry g_effectRegistry;
lamp::effects::PowerSwitch g_power;
lamp::effects::Crossfade g_crossfade;
lamp::settings::AppSettings g_settings;
lamp::settings::PreferencesSettingsBackend g_settingsBackend;
lamp::storage::LittleFsFileStore g_fileStore(LittleFS);
lamp::live::PresetRepository g_presetRepository(g_fileStore);
lamp::live::PlaylistRepository g_playlistRepository(g_fileStore);
lamp::live::PictureMemory g_pictureMemory(g_fileStore);
lamp::live::PixelStream g_pixelStream;
lamp::network::StreamSocket g_streamSocket;
lamp::network::ArduinoWiFiAdapter g_wifiAdapter;
lamp::network::WiFiSupervisor g_wifi(g_wifiAdapter);
lamp::network::LampAnnouncement g_announcement;
lamp::time::HttpTimeSource g_timeSource;
lamp::time::SystemClock g_systemClock;
lamp::time::LampClock g_clock(g_timeSource, g_systemClock);
lamp::sensors::WireBus g_i2cBus;
lamp::sensors::Aht30Source g_sensorSource(g_i2cBus);
lamp::sensors::SensorRuntimeService g_sensorRuntimeService;
lamp::sensors::RuntimeSensorState g_sensorState;
lamp::sensors::Warmth g_warmth;
lamp::sensors::Air g_roomAir;
lamp::update::ArduinoGitHubReleaseSource g_releaseSource(lamp::BuildInfo::githubRepo);
lamp::update::FirmwareImageWriter g_firmwareWriter;
lamp::update::Esp32FirmwareInstaller g_firmwareInstaller(g_firmwareWriter);
lamp::update::FirmwareUploadSession g_firmwareUpload(g_firmwareWriter);
lamp::update::BootHealth g_bootHealth;
lamp::update::FirmwareUpdateService g_updateService(
  lamp::update::BuildIdentity{lamp::config::kProductName, lamp::BuildInfo::version, lamp::BuildInfo::channel,
                lamp::BuildInfo::board, lamp::BuildInfo::hardwareType},
  g_releaseSource, g_firmwareInstaller);
lamp::live::runtime::LiveProgramService g_liveProgramService;
lamp::live::runtime::PlaylistScheduler g_playlistScheduler;
lamp::web::LampWebServer g_webServer;
unsigned long g_lastHeartbeatMs = 0;
unsigned long g_lastFpsReportMs = 0;
unsigned long g_frameCount = 0;
uint32_t g_fps = 0;
unsigned long g_lastLoopUs = 0;
unsigned long g_lastSensorRefreshMs = 0;
unsigned long g_lastPlaylistTickMs = 0;
unsigned long g_lastRenderMs = 0;
unsigned long g_lastProgressMs = 0;
unsigned long g_lastDarkFrameMs = 0;
unsigned long g_lastWiFiTickMs = 0;
unsigned long g_networkChangeRequestedMs = 0;
bool g_networkChangeRequested = false;
bool g_restartRequested = false;
bool g_wasLiveActive = false;
bool g_wasStreaming = false;
bool g_wasGuestOnScreen = false;
uint32_t g_shownRevision = 0;
std::string g_liveErrorSummary;

// Frame timing ring buffer for min/max/avg diagnostics.
static constexpr size_t kFrameTimeWindow = 64;
uint32_t g_frameTimesUs[kFrameTimeWindow] = {};
size_t g_frameTimeIndex = 0;
size_t g_frameTimeFilled = 0;

void renderEffectPass(unsigned long nowMs) {
  const unsigned long deltaMs = g_lastRenderMs == 0 ? 0 : nowMs - g_lastRenderMs;
  g_lastRenderMs = nowMs;

  lamp::live::runtime::RuntimeContext runtimeContext;
  runtimeContext.nowMs = static_cast<uint32_t>(nowMs);
  runtimeContext.deltaMs = static_cast<uint32_t>(deltaMs);
  runtimeContext.sensorAvailable = g_sensorState.available;
  runtimeContext.temperatureC = g_roomAir.temperatureC;
  runtimeContext.humidityPercent = g_roomAir.humidityPercent;

  const bool liveRendered =
      g_liveProgramService.render(runtimeContext, g_frameBuffer, &g_clockOverlay, g_clock.text());

  if (liveRendered) {
    g_wasLiveActive = true;
    return;
  }

  // Detect live→compiled transition: clear FB so stale DSL pixels
  // don't persist under a compiled effect that may not fill every pixel.
  if (g_wasLiveActive) {
    g_frameBuffer.clear();
    g_wasLiveActive = false;
  }

  lamp::effects::EffectContext effectContext{static_cast<uint32_t>(nowMs), g_frameBuffer};
  g_effectRegistry.renderActive(effectContext);
}

void renderOverlayPass(unsigned long nowMs) {
  // Clock for live effects rendered inside Executor via z-sorting
  if (g_liveProgramService.state().active) return;
  g_clockOverlay.render(g_clock.text(), g_frameBuffer, static_cast<uint32_t>(nowMs),
                        g_roomAir.temperatureC, g_roomAir.humidityPercent,
                        g_sensorState.available);
}

// Serialises the logical canvas for the browser preview: rows = height (physical X),
// columns = circumference (physical Y), 3 bytes per pixel.
void captureLogicalFrame(std::vector<uint8_t>& out) {
  out.reserve(static_cast<size_t>(lamp::config::kPixelCount) * 3U);
  for (int16_t row = 0; row < lamp::config::kLogicalWidth; ++row) {
    for (int16_t col = 0; col < lamp::config::kLogicalHeight; ++col) {
      const lamp::Rgb pixel = g_frameBuffer.getPixel(row, col);
      out.push_back(pixel.r);
      out.push_back(pixel.g);
      out.push_back(pixel.b);
    }
  }
}

uint8_t shownBrightness() {
  return g_power.dimmed(lamp::settings::normalizeBrightness(g_settings.display.brightness));
}

void commitFrame() {
  lamp::output::show(g_frameBuffer, shownBrightness());
}

// Writing a firmware image keeps the loop busy for up to a minute.
void showUpdateProgress(size_t written, size_t total) {
  const unsigned long nowMs = millis();
  const bool complete = total > 0 && written >= total;
  if (!complete && nowMs - g_lastProgressMs < lamp::config::kProgressFrameIntervalMs) {
    return;
  }
  g_lastProgressMs = nowMs;
  feedLoopWDT();
  lamp::effects::renderProgressColumn(g_frameBuffer, written, total);
  commitFrame();
}

bool isGuestOnScreen() {
  return lamp::guest() != nullptr && lamp::guest()->isOnScreen();
}

// False: there is nothing new for the lights.
bool renderFrame(unsigned long nowMs) {
  if (g_pixelStream.holds(nowMs)) {
    g_liveProgramService.rest();
    g_lastRenderMs = nowMs;
    if (!g_pixelStream.draw(nowMs, g_frameBuffer)) {
      return false;
    }
  } else if (isGuestOnScreen()) {
    g_liveProgramService.rest();
    lamp::guest()->draw(nowMs, g_frameBuffer);
    g_lastRenderMs = nowMs;
  } else {
    renderEffectPass(nowMs);
    renderOverlayPass(nowMs);
  }
  g_crossfade.blend(g_frameBuffer, nowMs);
  commitFrame();
  g_lastDarkFrameMs = nowMs - lamp::config::kDarkFrameIntervalMs;  // The first one is due at once.
  return true;
}

// The lamp is off and the processor is left to the network. The panels are told to stay dark
// again and again: a stray pulse on the data line can light a pixel.
void restInTheDark(unsigned long nowMs) {
  g_fps = 0;
  g_liveProgramService.rest();
  if (nowMs - g_lastDarkFrameMs >= lamp::config::kDarkFrameIntervalMs) {
    g_lastDarkFrameMs = nowMs;
    g_frameBuffer.clear();
    commitFrame();
  }
  delay(lamp::config::kDarkPauseMs);
}

// The guest comes and goes by requests of its own.
void noticeGuest(unsigned long nowMs) {
  const bool selected = isGuestOnScreen();
  const bool requested = selected && lamp::guest()->takeScreenRequested();
  if (selected == g_wasGuestOnScreen && !requested) {
    return;
  }
  const bool wasVisible = selected && g_wasGuestOnScreen && !g_pixelStream.isOn(nowMs) && g_power.isOn();
  g_wasGuestOnScreen = selected;
  if (g_wasGuestOnScreen) {
    g_pixelStream.refuse(nowMs);
    if (!g_power.isOn()) {
      g_power.turnOn(nowMs);
    }
  }
  if (!wasVisible) {
    g_crossfade.start(g_frameBuffer, nowMs);
  }
}

// Somebody has chosen another picture, or the playlist has moved on.
void noticeNewPicture(unsigned long nowMs) {
  const uint32_t revision = g_liveProgramService.revision();
  if (revision == g_shownRevision) {
    return;
  }
  g_shownRevision = revision;
  if (!g_power.isOn() && !g_liveProgramService.isDark()) {
    g_power.turnOn(nowMs);  // The playlist stands still while the lamp is off: somebody asked.
  }
  g_pixelStream.refuse(nowMs);  // The last word is with whoever has chosen a picture here.
  if (isGuestOnScreen()) {
    lamp::guest()->stepAside(nowMs);
    return;  // The change is noticed as the guest leaving.
  }
  if (!g_liveProgramService.continues()) {
    g_crossfade.start(g_frameBuffer, nowMs);
  }
}

// The stream writes straight into the frame, and the loop has nothing to do but to wait for it.
bool isStreamAwaited(unsigned long nowMs) {
  return !lamp::live::PixelStream::kMelts && g_pixelStream.holds(nowMs) && !g_power.isDark();
}

void receiveStream(unsigned long nowMs) {
  if (!g_wifi.state().address.empty()) {
    static uint8_t packet[lamp::live::PixelStream::kPacketBytes];
    const unsigned long startedMs = millis();
    for (int left = lamp::config::kStreamPacketsPerLoop; left > 0; --left) {
      const unsigned long spentMs = millis() - startedMs;
      const bool waits = isStreamAwaited(nowMs) && spentMs < lamp::config::kStreamPatienceMs;
      const size_t size = g_streamSocket.receive(
          packet, sizeof(packet), waits ? static_cast<uint32_t>(lamp::config::kStreamPatienceMs - spentMs) : 0U);
      if (size == 0 || g_pixelStream.take(packet, size, nowMs, g_frameBuffer)) {
        break;
      }
    }
  }
  g_pixelStream.tidy(nowMs);
  if (g_pixelStream.isOn(nowMs) != g_wasStreaming) {
    g_wasStreaming = !g_wasStreaming;
    if (g_wasStreaming && !lamp::live::PixelStream::kMelts) {
      g_crossfade.stop();  // The previous picture is already painted over.
    } else {
      g_crossfade.start(g_frameBuffer, nowMs);
    }
  }
}

void countFrame(unsigned long nowMs) {
  g_frameTimesUs[g_frameTimeIndex] = static_cast<uint32_t>(g_lastLoopUs);
  g_frameTimeIndex = (g_frameTimeIndex + 1) % kFrameTimeWindow;
  if (g_frameTimeFilled < kFrameTimeWindow) {
    ++g_frameTimeFilled;
  }

  ++g_frameCount;
  const unsigned long elapsedMs = nowMs - g_lastFpsReportMs;
  if (elapsedMs >= lamp::config::kFpsIntervalMs) {
    g_fps = g_frameCount * 1000UL / elapsedMs;
    g_frameCount = 0;
    g_lastFpsReportMs = nowMs;
  }
}

void seedFactoryPresets();

// The very first start has to format the partition. That takes long; mounting does not.
bool mountFileSystem(bool format) {
  // The data partition is labelled "littlefs" in partitions_ota.csv; the Arduino default
  // label is "spiffs", which silently left the lamp without persistent storage.
  const bool mounted = LittleFS.begin(format, "/littlefs", 10, "littlefs") &&
                       lamp::storage::ensureContentDirectories(LittleFS);
  g_fileStore.setReady(mounted);
  return mounted;
}

void prepareContent() {
  if (!g_fileStore.isReady()) {
    Serial.println("filesystem: not available, nothing will be saved");
    return;
  }

  const std::vector<std::string> presets = g_fileStore.list(lamp::storage::kPresetsDirectory);
  const std::vector<std::string> playlists = g_fileStore.list(lamp::storage::kPlaylistsDirectory);

  // Seed factory presets if /presets/ is empty (first boot)
  if (presets.empty()) {
    seedFactoryPresets();
  }
  g_presetRepository.titles();  // Read them now, not when somebody opens the page.

#if APP_IS_DEV
  Serial.print("filesystem: mounted presets=");
  Serial.print(static_cast<unsigned long>(presets.size()));
  Serial.print(" playlists=");
  Serial.println(static_cast<unsigned long>(playlists.size()));
#endif
}

void seedFactoryPresets() {
  if (!g_fileStore.isReady()) return;
  const std::vector<std::string> existing = g_fileStore.list(lamp::storage::kPresetsDirectory);
  if (!existing.empty()) return;

  // Sources come from resources/demo/*.lux (see scripts/embed_resources.py).
  for (size_t demoIndex = 0; demoIndex < kDemoPresetCount; ++demoIndex) {
    const EmbeddedDemoPreset& demo = kDemoPresets[demoIndex];
    lamp::live::PresetModel preset;
    preset.id = demo.id;
    preset.name = demo.name;
    preset.source = demo.source;
    preset.createdAt = "2026-06-02T00:00:00Z";
    preset.updatedAt = "2026-06-02T00:00:00Z";

    if (g_presetRepository.save(preset)) {
      Serial.print("factory: seeded preset ");
      Serial.println(demo.id);
    } else {
      Serial.print("factory: failed to seed preset ");
      Serial.println(demo.id);
    }
  }
}

lamp::sensors::Air airInside() {
  lamp::sensors::Air inside;
  inside.temperatureC = g_sensorState.temperatureC;
  inside.humidityPercent = g_sensorState.humidityPercent;
  return inside;
}

void takeWarmthOff() {
  g_roomAir = lamp::sensors::airInRoom(airInside(),
                                       g_settings.thermometer.degreesPerWatt * g_warmth.watts());
}

void refreshSensorState(uint32_t elapsedMs) {
  if (!lamp::config::kHasAmbientSensor) {
    g_sensorState.statusLine = "Sensor: not fitted";
    return;
  }
  g_sensorState = g_sensorRuntimeService.refresh(g_sensorState, g_sensorSource);
  // The picture of one moment in five seconds: over twenty minutes that is enough.
  g_warmth.add(lamp::sensors::wattsOf(g_frameBuffer, shownBrightness()), elapsedMs);
  takeWarmthOff();
}

lamp::web::ThermometerReading readThermometer() {
  lamp::web::ThermometerReading reading;
  reading.available = g_sensorState.available;
  reading.inside = airInside();
  reading.room = g_roomAir;
  reading.watts = g_warmth.watts();
  return reading;
}

void printClockState() {
  Serial.print("clock: ");
  Serial.print(lamp::time::clockCheckToString(g_clock.check()));
  Serial.print(" ");
  Serial.println(g_clock.text().c_str());
}

void printNetworkState() {
  const lamp::network::NetworkReport report =
      lamp::network::buildNetworkReport(g_wifi.state(), g_settings.network);
  Serial.print("network: ");
  Serial.print(report.link.c_str());
  Serial.print(" (");
  Serial.print(report.statusLine.c_str());
  Serial.print(") ");
  Serial.print(report.address.c_str());
  Serial.print(" ");
  Serial.println(report.problem.c_str());
}

// The network has come up, gone or moved to another address.
void applyNetworkState() {
  if (!g_wifi.state().address.empty()) {
    g_announcement.announce();
  }
  printNetworkState();
}

const char* describeResetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:
      return "power-on";
    case ESP_RST_EXT:
      return "external";
    case ESP_RST_SW:
      return "software";
    case ESP_RST_PANIC:
      return "panic";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
      return "watchdog";
    case ESP_RST_BROWNOUT:
      return "brownout";
    default:
      return "unknown";
  }
}

// An empty picture is how the lamp was switched off before it had a switch.
bool isShining() {
  return g_power.isOn() && !g_liveProgramService.isDark();
}

lamp::web::PowerStatus buildPowerStatus() {
  lamp::web::PowerStatus status;
  status.on = isShining();
  status.offInSeconds = (g_power.leftMs(millis()) + 999UL) / 1000UL;
  return status;
}

lamp::web::StatusSnapshot buildStatusSnapshot() {
  lamp::web::StatusSnapshot snapshot;
  snapshot.power = buildPowerStatus();
  snapshot.version = lamp::BuildInfo::version;
  snapshot.channel = lamp::BuildInfo::channel;
  snapshot.board = lamp::BuildInfo::board;
  snapshot.hardwareType = lamp::BuildInfo::hardwareType;
  if (lamp::guest() != nullptr) {
    snapshot.guest = lamp::guest()->statusJson();
  }
  snapshot.updateChannel = g_settings.update.channel;
  snapshot.updateState = lamp::update::firmwareUpdateStateToString(g_updateService.status().state);
  snapshot.availableVersion = g_updateService.status().lastRelease.available
                                  ? g_updateService.status().lastRelease.version
                                  : std::string();
  snapshot.updateError = g_updateService.status().error;
  snapshot.network = lamp::network::buildNetworkReport(g_wifi.state(), g_settings.network);
  snapshot.syncStatus = lamp::time::clockCheckToString(g_clock.check());
  snapshot.currentTime = g_clock.text();
  snapshot.sensorStatus = g_sensorState.statusLine;
  snapshot.sensorAvailable = g_sensorState.available;
  snapshot.temperatureC = g_roomAir.temperatureC;
  snapshot.temperatureOffsetC = g_roomAir.temperatureC - g_sensorState.temperatureC;
  snapshot.humidityPercent = g_roomAir.humidityPercent;
  if (const lamp::effects::IEffect* effect = g_effectRegistry.active()) {
    snapshot.activeEffect = effect->name();
  }
  const lamp::live::runtime::LiveProgramState liveState = g_liveProgramService.state();
  snapshot.activePresetId = liveState.activePresetId;
  if (!snapshot.activePresetId.empty()) {
    snapshot.activePresetName = g_presetRepository.nameOf(snapshot.activePresetId);
  }
  snapshot.autoplayEnabled = liveState.autoplayActive;
  snapshot.streaming = g_pixelStream.isOn(millis());
  snapshot.activePlaylistId = g_playlistScheduler.state().activePlaylistId;
  snapshot.liveErrorSummary = g_liveErrorSummary;
  snapshot.fps = g_fps;
  snapshot.loopUs = g_lastLoopUs;

  // Compute min/max/avg frame time over the ring buffer window.
  if (g_frameTimeFilled > 0) {
    uint32_t frameMin = UINT32_MAX;
    uint32_t frameMax = 0;
    uint64_t frameSum = 0;
    for (size_t i = 0; i < g_frameTimeFilled; ++i) {
      const uint32_t ft = g_frameTimesUs[i];
      if (ft < frameMin) frameMin = ft;
      if (ft > frameMax) frameMax = ft;
      frameSum += ft;
    }
    snapshot.frameTimeMinUs = frameMin;
    snapshot.frameTimeMaxUs = frameMax;
    snapshot.frameTimeAvgUs = static_cast<uint32_t>(frameSum / g_frameTimeFilled);
  }

  snapshot.uptimeSeconds = millis() / 1000UL;
  snapshot.resetReason = describeResetReason();
  snapshot.freeHeapBytes = ESP.getFreeHeap();
  snapshot.minFreeHeapBytes = ESP.getMinFreeHeap();
  snapshot.largestFreeBlockBytes = ESP.getMaxAllocHeap();
  snapshot.wifiRssiAvailable = lamp::network::hasInternetLink();
  if (snapshot.wifiRssiAvailable) {
    snapshot.wifiRssiDbm = WiFi.RSSI();
  }

  return snapshot;
}

lamp::web::TimeStatusSnapshot buildTimeStatusSnapshot() {
  lamp::web::TimeStatusSnapshot snapshot;
  snapshot.currentTime = g_clock.text();
  snapshot.timezone = g_settings.clock.timezone;
  snapshot.epoch = g_clock.now();
  snapshot.syncStatus = lamp::time::clockCheckToString(g_clock.check());
  snapshot.syncedAt = g_clock.checkedAt();
  return snapshot;
}

lamp::settings::AppSettings getCurrentSettings() {
  return g_settings;
}

void saveAndApplySettings(const lamp::settings::AppSettings& settings) {
  g_settings = settings;
  if (!lamp::settings::saveSettingsIfReady(g_settings, g_settingsBackend)) {
    Serial.println("settings: save skipped because NVS backend is unavailable");
  }
  g_clock.setTimezone(g_settings.clock.timezone);
  takeWarmthOff();
}

void requestNetworkChange() {
  g_networkChangeRequested = true;
  g_networkChangeRequestedMs = millis();
}

lamp::update::FirmwareReleaseInfo checkForFirmwareUpdates(const std::string& channelOverride) {
  lamp::settings::UpdateSettings updateSettings = g_settings.update;
  if (!channelOverride.empty()) {
    updateSettings.channel = channelOverride;
  }

  return g_updateService.check(updateSettings);
}

bool installFirmwareUpdate(std::string& error) {
  const bool installed = g_updateService.install(error);
  if (installed) {
    g_restartRequested = true;
  }
  return installed;
}

// The lamp's own network raised for want of the home one does not count: a new firmware has
// to get where the previous one was.
bool isReachableAsConfigured() {
  const lamp::network::WiFiState& wifi = g_wifi.state();
  return wifi.link == lamp::network::WiFiLink::kOnline ||
         (wifi.link == lamp::network::WiFiLink::kAccessPoint && wifi.ownNetworkUp);
}

void tendNetwork(unsigned long nowMs) {
  if (g_networkChangeRequested &&
      nowMs - g_networkChangeRequestedMs >= lamp::config::kNetworkChangeDelayMs) {
    g_networkChangeRequested = false;
    g_wifi.configure(g_settings.network, nowMs);
  }
  if (nowMs - g_lastWiFiTickMs < lamp::config::kWiFiTickIntervalMs) {
    return;
  }
  g_lastWiFiTickMs = nowMs;
  if (g_wifi.tick(nowMs)) {
    applyNetworkState();
  }
}

void tendClock(unsigned long nowMs) {
  if (g_clock.tick(nowMs, g_wifi.state().link == lamp::network::WiFiLink::kOnline)) {
    printClockState();
  }
}

void judgeNewFirmware(unsigned long nowMs) {
  switch (g_bootHealth.observe(nowMs, isReachableAsConfigured())) {
    case lamp::update::BootVerdict::kNone:
      break;
    case lamp::update::BootVerdict::kKeep:
      Serial.println("update: the new firmware works, keeping it");
      lamp::update::keepRunningImage();
      break;
    case lamp::update::BootVerdict::kRollBack:
      Serial.println("update: no network with the new firmware, going back");
      lamp::update::returnToPreviousImage();
      lamp::update::keepRunningImage();  // Nothing to return to.
      break;
  }
}

void printBootBanner() {
  Serial.println();
  Serial.print(lamp::config::kProductName);
  Serial.println(" bootstrap");
  Serial.print("board: ");
  Serial.println(lamp::BuildInfo::board);
  Serial.print("version: ");
  Serial.println(lamp::BuildInfo::version);
  Serial.print("channel: ");
  Serial.println(lamp::BuildInfo::channel);
  Serial.print("hardware type: ");
  Serial.println(lamp::BuildInfo::hardwareType);
  Serial.print("logical canvas: ");
  Serial.print(lamp::config::kLogicalWidth);
  Serial.print("x");
  Serial.println(lamp::config::kLogicalHeight);
  Serial.print("sample pixel map x=0 y=0 -> ");
  Serial.println(g_layout.toLinearIndex(0, 0));
  Serial.print("sample pixel map x=31 y=15 -> ");
  Serial.println(g_layout.toLinearIndex(31, 15));
  const lamp::Rgb bootPixel = g_frameBuffer.pixelAtIndex(g_layout.toLinearIndex(0, 0));
  Serial.print("boot pixel r=");
  Serial.print(bootPixel.r);
  Serial.print(" g=");
  Serial.print(bootPixel.g);
  Serial.print(" b=");
  Serial.println(bootPixel.b);
  if (const lamp::effects::IEffect* effect = g_effectRegistry.active()) {
    Serial.print("active effect: ");
    Serial.println(effect->name());
  }
  printClockState();
  Serial.print("sensor state: ");
  Serial.println(g_sensorState.statusLine.c_str());
  if (g_sensorState.available) {
    Serial.print("temperature C: ");
    Serial.println(g_sensorState.temperatureC);
    Serial.print("humidity %: ");
    Serial.println(g_sensorState.humidityPercent);
  }
}

void printHeartbeat(unsigned long nowMs) {
  Serial.print("heartbeat uptime_ms=");
  Serial.println(nowMs);
  printNetworkState();
  printClockState();
  Serial.print("sensor state: ");
  Serial.println(g_sensorState.statusLine.c_str());
}

// False: the lamp has not shown anything yet, or it is no longer there.
bool bringPictureBack() {
  const lamp::live::Picture picture = g_pictureMemory.recall();
  std::vector<lamp::live::Diagnostic> diagnostics;
  lamp::live::PresetModel preset;
  lamp::live::PlaylistModel playlist;
  switch (picture.kind) {
    case lamp::live::Picture::Kind::kPreset:
      return g_presetRepository.load(picture.content, preset) &&
             g_liveProgramService.activatePreset(preset, diagnostics);
    case lamp::live::Picture::Kind::kPlaylist:
      return g_playlistRepository.load(picture.content, playlist) &&
             g_playlistScheduler.start(playlist, g_presetRepository, g_liveProgramService,
                                       diagnostics);
    case lamp::live::Picture::Kind::kSource:
      return g_liveProgramService.runTemporary(picture.content, diagnostics);
    case lamp::live::Picture::Kind::kNone:
      break;
  }
  return false;
}

void showRememberedPicture() {
  if (!bringPictureBack()) {
    std::vector<lamp::live::Diagnostic> diagnostics;
    g_liveProgramService.runTemporary(kFireplaceSource, diagnostics);
  }
}

// Before anything slow, so that the lamp lights up as soon as it gets power.
void startPicture() {
  lamp::output::begin();
  g_effectRegistry.add(g_bootEffect);
  showRememberedPicture();
  g_shownRevision = g_liveProgramService.revision();
  renderFrame(0);
}

void applyPowerRequest(const lamp::web::PowerRequest& request) {
  using Kind = lamp::web::PowerRequest::Kind;
  const unsigned long nowMs = millis();
  if (request.kind == Kind::kOff || (request.kind == Kind::kToggle && isShining())) {
    g_power.turnOff(nowMs);
    return;
  }
  if (request.kind == Kind::kOffIn) {
    g_power.turnOffIn(request.minutes * 60UL * 1000UL, nowMs);
    if (request.minutes == 0) {
      return;  // The timer is called off, nothing else.
    }
  } else {
    g_power.turnOn(nowMs);
  }
  if (g_liveProgramService.isDark()) {
    showRememberedPicture();
  }
}

void startLog() {
#if ARDUINO_USB_CDC_ON_BOOT
  // The lamp usually stands without a computer: what nobody reads is dropped, not waited for.
  Serial.setTxBufferSize(lamp::config::kLogBufferBytes);
  Serial.setTxTimeoutMs(0);
#endif
  Serial.begin(115200);
}

void loadSettings() {
  if (!g_settingsBackend.begin()) {
    Serial.println("settings: failed to initialize NVS backend, using defaults");
    return;
  }
  lamp::settings::loadSettingsIfReady(g_settingsBackend, g_settings);
}

void connectWebServer() {
  g_webServer.setSettingsCallbacks(getCurrentSettings, saveAndApplySettings);
  g_webServer.setNetworkSavedCallback(requestNetworkChange);
  g_webServer.setFrameProvider(captureLogicalFrame);
  g_webServer.setPowerCallbacks(buildPowerStatus, applyPowerRequest);
  g_webServer.setThermometerCallback(readThermometer);
  g_firmwareWriter.setProgressCallback(showUpdateProgress);
  g_webServer.setUpdateCallbacks(checkForFirmwareUpdates, installFirmwareUpdate);
  g_webServer.setFirmwareUpload(&g_firmwareUpload, []() { g_restartRequested = true; });
  g_webServer.setStatusCallback(buildStatusSnapshot);
  g_webServer.setTimeStatusCallback(buildTimeStatusSnapshot);
  g_webServer.setPresetServices(&g_presetRepository, &g_liveProgramService, &g_pictureMemory);
  g_webServer.setPlaylistServices(&g_playlistRepository, &g_presetRepository, &g_playlistScheduler,
                                  &g_liveProgramService);
  if (lamp::guest() != nullptr) {
    lamp::guest()->begin(g_webServer.server());
  }
}

// From here on a lamp that freezes restarts.
void watchLoop() {
  esp_task_wdt_init(lamp::config::kLoopWatchdogSeconds, true);
  enableLoopWDT();
}

}  // namespace

// Counts only the memory that bytes can be put into: ESP.getFreeHeap() adds the instruction RAM.
bool hasRoomForNetwork() {
  return heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) >= lamp::config::kNetworkRoomBytes;
}

void setup() {
  lamp::networkRoomCheck() = hasRoomForNetwork;
  // A new firmware is watched from its first step: one that freezes while starting has to
  // give way to the previous one, and only a restart makes it do so.
  const bool onProbation = lamp::update::isRunningImageOnProbation();
  if (onProbation) {
    watchLoop();
  }
  startLog();
  loadSettings();
  g_clock.setTimezone(g_settings.clock.timezone);
  const bool formatted = mountFileSystem(false);
  startPicture();
  if (!formatted) {
    mountFileSystem(true);
  }
  prepareContent();
  if (!onProbation) {
    watchLoop();  // Not earlier: the very first start formats the file system, which takes long.
  }
  g_bootHealth = lamp::update::BootHealth(onProbation);
  connectWebServer();
  g_warmth = lamp::sensors::Warmth(esp_reset_reason() != ESP_RST_POWERON);
  refreshSensorState(0);  // Starts the first measurement; the loop picks it up at once.
  g_lastSensorRefreshMs = millis() - lamp::config::kSensorRefreshIntervalMs +
                          lamp::sensors::Aht30Source::kMeasuringMs;
  g_wifi.configure(g_settings.network, millis());
  applyNetworkState();
  g_webServer.begin();
#if APP_IS_DEV
  printBootBanner();
#endif
}

void loop() {
  g_webServer.loop();
  if (g_restartRequested) {
    delay(250);
    ESP.restart();
  }
  const unsigned long now = millis();
  tendNetwork(now);
  tendClock(now);
  judgeNewFirmware(now);
  g_pictureMemory.tick(now);
  g_power.tick(now);
  const unsigned long playlistDeltaMs = g_lastPlaylistTickMs == 0 ? 0 : now - g_lastPlaylistTickMs;
  g_lastPlaylistTickMs = now;
  g_playlistScheduler.syncWithRuntime(g_liveProgramService);
  if (g_power.isOn() && !isGuestOnScreen()) {
    std::vector<lamp::live::Diagnostic> playlistDiagnostics;
    g_playlistScheduler.advance(static_cast<uint32_t>(playlistDeltaMs), g_presetRepository,
                                g_liveProgramService, playlistDiagnostics);
  }
  noticeNewPicture(now);
  if (lamp::guest() != nullptr) {
    lamp::guest()->tick(now);
  }
  noticeGuest(now);
  receiveStream(now);
  if (lamp::config::kHasAmbientSensor && now - g_lastSensorRefreshMs >= lamp::config::kSensorRefreshIntervalMs) {
    refreshSensorState(now - g_lastSensorRefreshMs);
    g_lastSensorRefreshMs = now;
  }
#if APP_IS_DEV
  if (now - g_lastHeartbeatMs >= 5000UL) {
    g_lastHeartbeatMs = now;
    printHeartbeat(now);
  }
#endif
  if (g_power.isDark()) {
    restInTheDark(now);
    return;
  }
  const unsigned long loopStart = micros();
  if (!renderFrame(now)) {
    delay(1);  // No whole frame from the network yet; the wait for it is in receiveStream().
    return;
  }
  g_lastLoopUs = micros() - loopStart;
  // Cap frame rate for simple effects to avoid burning CPU.
  // Complex effects that already exceed the target are unaffected.
  // A stream sets its own pace, and its next packets may be here already.
  if (g_lastLoopUs < lamp::config::kTargetFrameTimeUs && !isStreamAwaited(now)) {
    delayMicroseconds(lamp::config::kTargetFrameTimeUs - g_lastLoopUs);
    g_lastLoopUs = micros() - loopStart;  // re-measure to include delay
  }

  countFrame(now);
}
