#pragma once

#include <functional>
#include <vector>

#include <WebServer.h>

#include "live/Diagnostic.h"
#include "live/LiveRequestJson.h"
#include "live/PictureMemory.h"
#include "live/PlaylistRepository.h"
#include "live/PresetRepository.h"
#include "live/runtime/LiveProgramService.h"
#include "live/runtime/PlaylistScheduler.h"
#include "settings/AppSettings.h"
#include "update/FirmwareReleaseInfo.h"
#include "update/IFirmwareUpload.h"
#include "web/EmbeddedAsset.h"
#include "web/LiveApi.h"
#include "web/NetworkSettingsJson.h"
#include "web/PlaylistApi.h"
#include "web/PowerApi.h"
#include "web/PresetApi.h"
#include "web/StatusJsonBuilder.h"
#include "web/ThermometerJson.h"
#include "web/TimeSettingsJson.h"
#include "web/TimeStatusJson.h"

namespace lamp::web {

class LampWebServer {
 public:
  using SettingsGetter = std::function<settings::AppSettings()>;
  using SettingsSaver = std::function<void(const settings::AppSettings&)>;
  using UpdateChecker = std::function<update::FirmwareReleaseInfo(const std::string& channelOverride)>;
  using UpdateInstaller = std::function<bool(std::string& error)>;
  using StatusGetter = std::function<StatusSnapshot()>;
  using TimeStatusGetter = std::function<TimeStatusSnapshot()>;
  // Fills `out` with the current logical frame: rows from the top, columns, RGB. Used by the
  // browser preview.
  using FrameProvider = std::function<void(std::vector<uint8_t>& out)>;
  using PowerGetter = std::function<PowerStatus()>;
  using PowerSetter = std::function<void(const PowerRequest&)>;
  using ThermometerGetter = std::function<ThermometerReading()>;

  LampWebServer();

  void begin();
  void loop();
  // For the requests of a guest, see Guest.h.
  WebServer& server() { return server_; }
  void setStatusCallback(StatusGetter getter);
  void setSettingsCallbacks(SettingsGetter getter, SettingsSaver saver);
  // Called on every "save" of the network form, even with nothing changed: the user asks
  // the lamp to try once more.
  void setNetworkSavedCallback(std::function<void()> onNetworkSaved);
  void setPresetServices(live::PresetRepository* repository,
                         live::runtime::LiveProgramService* runtimeService,
                         live::PictureMemory* pictureMemory);
  void setPlaylistServices(live::PlaylistRepository* playlistRepository,
                           live::PresetRepository* presetRepository,
                           live::runtime::PlaylistScheduler* scheduler,
                           live::runtime::LiveProgramService* runtimeService);
  void setUpdateCallbacks(UpdateChecker checker, UpdateInstaller installer);
  // `upload` takes the firmware files sent by a browser; `onInstalled` is called when one of
  // them is ready to be started.
  void setFirmwareUpload(update::IFirmwareUpload* upload, std::function<void()> onInstalled);
  void setTimeStatusCallback(TimeStatusGetter getter);
  void setFrameProvider(FrameProvider provider);
  void setPowerCallbacks(PowerGetter getter, PowerSetter setter);
  void setThermometerCallback(ThermometerGetter getter);

 private:
  void registerRoutes();
  void handleNotFound();
  void handleRoot();
  void handleFavicon();
  void handleScript();
  void handleStyles();
  void handleStatus();
  void handleGetNetworkSettings();
  void handleUpdateNetworkSettings();
  void handleGetTimeSettings();
  void handleUpdateTimeSettings();
  void handleTimeStatus();
  void handleFrame();
  void handleGetPower();
  void handleSetPower();
  void handleGetDisplaySettings();
  void handleUpdateDisplaySettings();
  void handleGetThermometer();
  void handleSetThermometer();
  void handleGetUpdateSettings();
  void handleUpdateSettings();
  void handleCurrentUpdate();
  void handleCheckUpdates();
  void handleInstallUpdate();
  void receiveFirmwareFile();
  void beginFirmwareFile();
  void handleFirmwareUploaded();
  void handleLiveValidate();
  void handleLiveRun();
  void handleListPresets();
  void handleListPlaylists();
  void handlePutPreset();
  void handlePresetByPath();
  void handlePlaylistByPath();
  // Copies the body of the request out; false after answering that it is too long.
  bool takeBody(std::string& body);
  void sendEmbeddedAsset(const EmbeddedAsset& asset);

  WebServer server_;
  StatusGetter statusGetter_;
  SettingsGetter getSettings_;
  SettingsSaver saveSettings_;
  std::function<void()> onNetworkSaved_;
  UpdateChecker checkUpdates_;
  UpdateInstaller installUpdate_;
  update::IFirmwareUpload* firmwareUpload_ = nullptr;
  std::function<void()> onFirmwareInstalled_;
  bool firmwareInstalled_ = false;
  std::string firmwareUploadError_;
  TimeStatusGetter timeStatusGetter_;
  FrameProvider frameProvider_;
  PowerGetter getPower_;
  PowerSetter setPower_;
  ThermometerGetter getThermometer_;
  std::vector<uint8_t> frameScratch_;
  live::PresetRepository* presetRepository_ = nullptr;
  live::PlaylistRepository* playlistRepository_ = nullptr;
  live::runtime::PlaylistScheduler* playlistScheduler_ = nullptr;
  live::runtime::LiveProgramService* liveProgramService_ = nullptr;
  live::PictureMemory* pictureMemory_ = nullptr;
};

}  // namespace lamp::web
