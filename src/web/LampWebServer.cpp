#include "web/LampWebServer.h"

#include <pgmspace.h>
#include <stdlib.h>

#include <utility>

#include "embedded_resources.h"
#include "web/JsonText.h"
#include "web/TimeStatusJson.h"

namespace lamp::web {

namespace {

lamp::live::Diagnostic makeDiagnostic(uint32_t line, uint32_t column,
                                     const std::string& message) {
  lamp::live::Diagnostic diagnostic;
  diagnostic.line = line;
  diagnostic.column = column;
  diagnostic.message = message;
  return diagnostic;
}

// A web page from elsewhere cannot send a request with a header of its own unless the lamp
// allows it, and the lamp does not: only its own page is able to replace the firmware.
constexpr const char* kFirmwareSizeHeader = "X-Firmware-Size";
constexpr const char* kUploadForbidden = "upload-forbidden";

// The tag of the page the browser already has.
constexpr const char* kIfNoneMatchHeader = "If-None-Match";

std::string buildRefusal(const std::string& message) {
  std::vector<lamp::live::Diagnostic> diagnostics;
  diagnostics.push_back(makeDiagnostic(0U, 0U, message));
  return lamp::live::buildDiagnosticResponseJson(false, diagnostics);
}

bool startsWith(const std::string& value, const char* prefix) {
  return value.rfind(prefix, 0) == 0;
}

std::string trimPresetPath(const std::string& uri) {
  static constexpr const char* kPrefix = "/api/presets/";
  return uri.substr(std::char_traits<char>::length(kPrefix));
}

std::string trimPlaylistPath(const std::string& uri) {
  static constexpr const char* kPrefix = "/api/playlists/";
  return uri.substr(std::char_traits<char>::length(kPrefix));
}

// A preset comes with its program, and WebServer::send() would make one more copy of it.
void sendPresetApiResponse(WebServer& server, const PresetApiResponse& response) {
  server.setContentLength(response.body.size());
  server.send(response.statusCode, "application/json", "");
  server.sendContent(response.body.c_str(), response.body.size());
}

void sendPlaylistApiResponse(WebServer& server, const PlaylistApiResponse& response) {
  server.send(response.statusCode, "application/json", response.body.c_str());
}

std::string buildUpdateSettingsJson(const lamp::settings::AppSettings& settings) {
  std::string json = "{";
  json += "\"channel\":\"";
  json += escapeJson(settings.update.channel);
  json += "\"}";
  return json;
}

std::string buildDisplaySettingsJson(const lamp::settings::AppSettings& settings) {
  std::string json = "{\"brightness\":";
  json += std::to_string(static_cast<int>(settings.display.brightness));
  json += ",\"maxBrightness\":";
  json += std::to_string(static_cast<int>(lamp::config::kMaxBrightness));
  json += "}";
  return json;
}

std::string buildCurrentUpdateJson(const StatusSnapshot& snapshot) {
  std::string json = "{";
  json += "\"version\":\"" + escapeJson(snapshot.version) + "\",";
  json += "\"channel\":\"" + escapeJson(snapshot.channel) + "\",";
  json += "\"board\":\"" + escapeJson(snapshot.board) + "\",";
  json += "\"hardwareType\":\"" + escapeJson(snapshot.hardwareType) + "\",";
  json += "\"updateChannel\":\"" + escapeJson(snapshot.updateChannel) + "\",";
  json += "\"updateState\":\"" + escapeJson(snapshot.updateState) + "\",";
  json += "\"availableVersion\":\"" + escapeJson(snapshot.availableVersion) + "\",";
  json += "\"updateError\":\"" + escapeJson(snapshot.updateError) + "\"}";
  return json;
}

std::string buildCheckUpdatesJson(const lamp::update::FirmwareReleaseInfo& release) {
  std::string json = "{";
  json += "\"hasUpdate\":";
  json += release.available ? "true" : "false";
  json += ",\"channel\":\"" + escapeJson(release.channel) + "\",";
  json += "\"version\":\"" + escapeJson(release.version) + "\",";
  json += "\"assetName\":\"" + escapeJson(release.assetName) + "\",";
  json += "\"downloadUrl\":\"" + escapeJson(release.assetUrl) + "\",";
  json += "\"checksumUrl\":\"" + escapeJson(release.checksumUrl) + "\",";
  json += "\"error\":\"" + escapeJson(release.error) + "\"}";
  return json;
}

void sendInstallResult(WebServer& server, bool installed, const std::string& error) {
  if (installed) {
    server.send(200, "application/json", "{\"success\":true,\"rebooting\":true}");
    return;
  }
  const std::string json = "{\"success\":false,\"error\":\"" + escapeJson(error) + "\"}";
  server.send(error == kUploadForbidden ? 403 : 400, "application/json", json.c_str());
}

}  // namespace

LampWebServer::LampWebServer() : server_(80) {}

void LampWebServer::begin() {
  registerRoutes();
  const char* headers[] = {kFirmwareSizeHeader, kIfNoneMatchHeader};
  server_.collectHeaders(headers, sizeof(headers) / sizeof(headers[0]));
  server_.begin();
}

void LampWebServer::loop() {
  server_.handleClient();
}

void LampWebServer::setStatusCallback(StatusGetter getter) {
  statusGetter_ = getter;
}

void LampWebServer::setSettingsCallbacks(SettingsGetter getter, SettingsSaver saver) {
  getSettings_ = getter;
  saveSettings_ = saver;
}

void LampWebServer::setNetworkSavedCallback(std::function<void()> onNetworkSaved) {
  onNetworkSaved_ = std::move(onNetworkSaved);
}

void LampWebServer::setPresetServices(live::PresetRepository* repository,
                                      live::runtime::LiveProgramService* runtimeService,
                                      live::PictureMemory* pictureMemory) {
  presetRepository_ = repository;
  liveProgramService_ = runtimeService;
  pictureMemory_ = pictureMemory;
}

void LampWebServer::setPlaylistServices(live::PlaylistRepository* playlistRepository,
                                        live::PresetRepository* presetRepository,
                                        live::runtime::PlaylistScheduler* scheduler,
                                        live::runtime::LiveProgramService* runtimeService) {
  playlistRepository_ = playlistRepository;
  presetRepository_ = presetRepository;
  playlistScheduler_ = scheduler;
  liveProgramService_ = runtimeService;
}

void LampWebServer::setUpdateCallbacks(UpdateChecker checker, UpdateInstaller installer) {
  checkUpdates_ = checker;
  installUpdate_ = installer;
}

void LampWebServer::setFirmwareUpload(update::IFirmwareUpload* upload,
                                      std::function<void()> onInstalled) {
  firmwareUpload_ = upload;
  onFirmwareInstalled_ = std::move(onInstalled);
}

void LampWebServer::setTimeStatusCallback(TimeStatusGetter getter) {
  timeStatusGetter_ = getter;
}

void LampWebServer::setFrameProvider(FrameProvider provider) {
  frameProvider_ = provider;
}

void LampWebServer::setPowerCallbacks(PowerGetter getter, PowerSetter setter) {
  getPower_ = getter;
  setPower_ = setter;
}

void LampWebServer::setThermometerCallback(ThermometerGetter getter) {
  getThermometer_ = getter;
}

void LampWebServer::registerRoutes() {
  server_.on("/", [this]() { handleRoot(); });
  server_.on("/draw", [this]() { handleRoot(); });  // the same page, opened where one draws
  server_.on("/favicon.svg", [this]() { handleFavicon(); });
  server_.on("/script.js", [this]() { handleScript(); });
  server_.on("/styles.css", [this]() { handleStyles(); });
  server_.on("/api/status", [this]() { handleStatus(); });
  server_.on("/api/settings/network", HTTP_GET, [this]() { handleGetNetworkSettings(); });
  server_.on("/api/settings/network", HTTP_POST, [this]() { handleUpdateNetworkSettings(); });
  server_.on("/api/settings/time", HTTP_GET, [this]() { handleGetTimeSettings(); });
  server_.on("/api/settings/time", HTTP_POST, [this]() { handleUpdateTimeSettings(); });
  server_.on("/api/settings/sensor", HTTP_GET, [this]() { handleGetThermometer(); });
  server_.on("/api/settings/sensor", HTTP_POST, [this]() { handleSetThermometer(); });
  server_.on("/api/time", HTTP_GET, [this]() { handleTimeStatus(); });
  server_.on("/api/frame", HTTP_GET, [this]() { handleFrame(); });
  server_.on("/api/power", HTTP_GET, [this]() { handleGetPower(); });
  server_.on("/api/power", HTTP_POST, [this]() { handleSetPower(); });
  server_.on("/api/settings/display", HTTP_GET, [this]() { handleGetDisplaySettings(); });
  server_.on("/api/settings/display", HTTP_POST, [this]() { handleUpdateDisplaySettings(); });
  server_.on("/api/update/current", HTTP_GET, [this]() { handleCurrentUpdate(); });
  server_.on("/api/update/check", HTTP_POST, [this]() { handleCheckUpdates(); });
  server_.on("/api/update/install", HTTP_POST, [this]() { handleInstallUpdate(); });
  server_.on("/api/update/upload", HTTP_POST, [this]() { handleFirmwareUploaded(); },
             [this]() { receiveFirmwareFile(); });
  server_.on("/api/update/settings", HTTP_GET, [this]() { handleGetUpdateSettings(); });
  server_.on("/api/update/settings", HTTP_POST, [this]() { handleUpdateSettings(); });
  server_.on("/api/live/validate", HTTP_POST, [this]() { handleLiveValidate(); });
  server_.on("/api/live/run", HTTP_POST, [this]() { handleLiveRun(); });
  server_.on("/api/presets", HTTP_GET, [this]() { handleListPresets(); });
  server_.on("/api/presets", HTTP_PUT, [this]() { handlePutPreset(); });
  server_.on("/api/playlists", HTTP_GET, [this]() { handleListPlaylists(); });
  server_.on("/api/playlists/stop", HTTP_POST, [this]() { handlePlaylistByPath(); });
  server_.onNotFound([this]() { handleNotFound(); });
}

void LampWebServer::handleNotFound() {
  const std::string uri = server_.uri().c_str();
  if (startsWith(uri, "/api/presets/")) {
    handlePresetByPath();
    return;
  }
  if (startsWith(uri, "/api/playlists/")) {
    handlePlaylistByPath();
    return;
  }

  server_.send(404, "application/json", "{\"error\":\"not found\"}");
}

void LampWebServer::handleRoot() {
  sendEmbeddedAsset(
      makeCompressedTextAsset(indexHtml, indexHtml_len, "text/html; charset=utf-8", indexHtml_tag));
}

void LampWebServer::handleFavicon() {
  sendEmbeddedAsset(
      makeCompressedTextAsset(faviconSvg, faviconSvg_len, "image/svg+xml", faviconSvg_tag));
}

void LampWebServer::handleScript() {
  sendEmbeddedAsset(makeCompressedTextAsset(
      scriptJs, scriptJs_len, "application/javascript; charset=utf-8", scriptJs_tag));
}

void LampWebServer::handleStyles() {
  sendEmbeddedAsset(
      makeCompressedTextAsset(stylesCss, stylesCss_len, "text/css; charset=utf-8", stylesCss_tag));
}

void LampWebServer::handleStatus() {
  if (!statusGetter_) {
    server_.send(500, "application/json", "{\"error\":\"status unavailable\"}");
    return;
  }

  server_.send(200, "application/json", buildStatusJson(statusGetter_()).c_str());
}

void LampWebServer::handleGetNetworkSettings() {
  if (!getSettings_) {
    server_.send(500, "application/json", "{\"error\":\"settings unavailable\"}");
    return;
  }

  server_.send(200, "application/json", buildNetworkSettingsJson(getSettings_()).c_str());
}

void LampWebServer::handleUpdateNetworkSettings() {
  if (!getSettings_ || !saveSettings_) {
    server_.send(500, "application/json", "{\"error\":\"settings unavailable\"}");
    return;
  }

  settings::AppSettings settings = getSettings_();
  std::string error;
  const bool applied = applyNetworkSettingsUpdate(
      server_.arg("mode").c_str(), server_.arg("accessPointName").c_str(),
      server_.arg("clientSsid").c_str(), server_.arg("clientPassword").c_str(), settings,
      error);
  if (!applied) {
    server_.send(400, "application/json", ("{\"error\":\"" + error + "\"}").c_str());
    return;
  }

  saveSettings_(settings);
  server_.send(200, "application/json", buildNetworkSettingsJson(settings).c_str());
  if (onNetworkSaved_) {
    onNetworkSaved_();
  }
}

void LampWebServer::handleGetTimeSettings() {
  if (!getSettings_) {
    server_.send(500, "application/json", "{\"error\":\"settings unavailable\"}");
    return;
  }

  server_.send(200, "application/json", buildTimeSettingsJson(getSettings_()).c_str());
}

void LampWebServer::handleUpdateTimeSettings() {
  if (!getSettings_ || !saveSettings_) {
    server_.send(500, "application/json", "{\"error\":\"settings unavailable\"}");
    return;
  }

  settings::AppSettings settings = getSettings_();
  if (!applyTimeSettingsUpdate(server_.arg("timezone").c_str(), settings)) {
    server_.send(400, "application/json", "{\"error\":\"invalid timezone\"}");
    return;
  }

  saveSettings_(settings);
  server_.send(200, "application/json", buildTimeSettingsJson(settings).c_str());
}

void LampWebServer::handleTimeStatus() {
  if (!timeStatusGetter_) {
    server_.send(500, "application/json", "{\"error\":\"time service unavailable\"}");
    return;
  }

  const TimeStatusSnapshot snapshot = timeStatusGetter_();
  server_.send(200, "application/json", buildTimeStatusJson(snapshot).c_str());
}

void LampWebServer::handleFrame() {
  if (!frameProvider_) {
    server_.send(503, "application/json", "{\"error\":\"frame unavailable\"}");
    return;
  }

  frameScratch_.clear();
  frameProvider_(frameScratch_);
  server_.sendHeader("Cache-Control", "no-store");
  server_.send_P(200, "application/octet-stream",
                 reinterpret_cast<const char*>(frameScratch_.data()), frameScratch_.size());
}

void LampWebServer::handleGetPower() {
  if (!getPower_) {
    server_.send(500, "application/json", "{\"error\":\"power unavailable\"}");
    return;
  }
  server_.send(200, "application/json", buildPowerJson(getPower_()).c_str());
}

void LampWebServer::handleSetPower() {
  if (!getPower_ || !setPower_) {
    server_.send(500, "application/json", "{\"error\":\"power unavailable\"}");
    return;
  }
  const PowerRequest request =
      parsePowerRequest(server_.arg("on").c_str(), server_.arg("offInMinutes").c_str());
  if (request.kind == PowerRequest::Kind::kInvalid) {
    server_.send(400, "application/json",
                 "{\"error\":\"on=1, on=0, on=toggle or offInMinutes=0..720 is required\"}");
    return;
  }
  setPower_(request);
  server_.send(200, "application/json", buildPowerJson(getPower_()).c_str());
}

void LampWebServer::handleGetDisplaySettings() {
  if (!getSettings_) {
    server_.send(500, "application/json", "{\"error\":\"settings unavailable\"}");
    return;
  }

  server_.send(200, "application/json", buildDisplaySettingsJson(getSettings_()).c_str());
}

void LampWebServer::handleUpdateDisplaySettings() {
  if (!getSettings_ || !saveSettings_) {
    server_.send(500, "application/json", "{\"error\":\"settings unavailable\"}");
    return;
  }

  const String raw = server_.arg("brightness");
  if (raw.length() == 0) {
    server_.send(400, "application/json", "{\"error\":\"brightness is required\"}");
    return;
  }

  settings::AppSettings settings = getSettings_();
  settings.display.brightness = settings::normalizeBrightness(raw.toInt());
  saveSettings_(settings);
  server_.send(200, "application/json", buildDisplaySettingsJson(settings).c_str());
}

void LampWebServer::handleGetThermometer() {
  if (!getThermometer_) {
    server_.send(500, "application/json", "{\"error\":\"sensor unavailable\"}");
    return;
  }

  server_.send(200, "application/json", buildThermometerJson(getThermometer_()).c_str());
}

void LampWebServer::handleSetThermometer() {
  if (!getSettings_ || !saveSettings_ || !getThermometer_) {
    server_.send(500, "application/json", "{\"error\":\"settings unavailable\"}");
    return;
  }

  settings::AppSettings settings = getSettings_();
  std::string error;
  if (server_.arg("reset") == "1") {
    settings.thermometer = settings::ThermometerSettings();
  } else if (!applyActualTemperature(server_.arg("actualC").c_str(), getThermometer_(), settings, error)) {
    server_.send(400, "application/json", ("{\"error\":\"" + error + "\"}").c_str());
    return;
  }

  saveSettings_(settings);
  server_.send(200, "application/json", buildThermometerJson(getThermometer_()).c_str());
}

void LampWebServer::handleGetUpdateSettings() {
  if (!getSettings_) {
    server_.send(500, "application/json", "{\"error\":\"settings unavailable\"}");
    return;
  }

  server_.send(200, "application/json", buildUpdateSettingsJson(getSettings_()).c_str());
}

void LampWebServer::handleUpdateSettings() {
  if (!getSettings_ || !saveSettings_) {
    server_.send(500, "application/json", "{\"error\":\"settings unavailable\"}");
    return;
  }

  const std::string channel = server_.arg("channel").c_str();
  if (channel != "stable" && channel != "dev") {
    server_.send(400, "application/json", "{\"error\":\"invalid update channel\"}");
    return;
  }

  settings::AppSettings settings = getSettings_();
  settings.update.channel = channel;
  saveSettings_(settings);
  server_.send(200, "application/json", buildUpdateSettingsJson(settings).c_str());
}

void LampWebServer::handleCurrentUpdate() {
  if (!statusGetter_) {
    server_.send(500, "application/json", "{\"error\":\"status unavailable\"}");
    return;
  }

  server_.send(200, "application/json", buildCurrentUpdateJson(statusGetter_()).c_str());
}

void LampWebServer::handleCheckUpdates() {
  if (!checkUpdates_) {
    server_.send(500, "application/json", "{\"error\":\"update checker unavailable\"}");
    return;
  }

  const lamp::update::FirmwareReleaseInfo release =
      checkUpdates_(server_.arg("channel").c_str());
  server_.send(200, "application/json", buildCheckUpdatesJson(release).c_str());
}

void LampWebServer::handleInstallUpdate() {
  if (!installUpdate_) {
    server_.send(500, "application/json", "{\"error\":\"update installer unavailable\"}");
    return;
  }

  std::string error;
  const bool installed = installUpdate_(error);
  sendInstallResult(server_, installed, error);
}

// Called by the web server for every piece of the file, before handleFirmwareUploaded(). After
// a failure the rest of the file is let through: the browser reads the answer only then.
void LampWebServer::receiveFirmwareFile() {
  if (firmwareUpload_ == nullptr) {
    return;
  }

  const HTTPUpload& piece = server_.upload();
  if (piece.status == UPLOAD_FILE_START) {
    beginFirmwareFile();
    return;
  }
  if (piece.status == UPLOAD_FILE_ABORTED) {
    firmwareUpload_->abort();
    firmwareUploadError_ = "upload-aborted";
    return;
  }
  if (!firmwareUploadError_.empty()) {
    return;
  }

  if (piece.status == UPLOAD_FILE_WRITE) {
    firmwareUpload_->write(piece.buf, piece.currentSize, firmwareUploadError_);
  } else if (piece.status == UPLOAD_FILE_END) {
    firmwareInstalled_ = firmwareUpload_->finish(firmwareUploadError_);
    if (firmwareInstalled_ && onFirmwareInstalled_) {
      onFirmwareInstalled_();
    }
  }
}

void LampWebServer::beginFirmwareFile() {
  firmwareInstalled_ = false;
  firmwareUploadError_.clear();

  const String size = server_.header(kFirmwareSizeHeader);
  if (size.isEmpty()) {
    firmwareUploadError_ = kUploadForbidden;
    return;
  }
  firmwareUpload_->begin(strtoul(size.c_str(), nullptr, 10), firmwareUploadError_);
}

void LampWebServer::handleFirmwareUploaded() {
  if (!firmwareInstalled_ && firmwareUploadError_.empty()) {
    firmwareUploadError_ = "upload-empty";
  }
  sendInstallResult(server_, firmwareInstalled_, firmwareUploadError_);
  firmwareInstalled_ = false;
  firmwareUploadError_.clear();
}

void LampWebServer::handleLiveValidate() {
  if (liveProgramService_ == nullptr) {
    server_.send(500, "application/json", "{\"error\":\"live runtime unavailable\"}");
    return;
  }

  std::string body;
  if (!takeBody(body)) return;
  const LiveApiResponse response = handleLiveValidateRequest(*liveProgramService_, std::move(body));
  server_.send(response.statusCode, "application/json", response.body.c_str());
}

void LampWebServer::handleLiveRun() {
  if (liveProgramService_ == nullptr || pictureMemory_ == nullptr) {
    server_.send(500, "application/json", "{\"error\":\"live runtime unavailable\"}");
    return;
  }

  std::string body;
  if (!takeBody(body)) return;
  const LiveApiResponse response =
      handleLiveRunRequest(*liveProgramService_, *pictureMemory_, std::move(body));
  server_.send(response.statusCode, "application/json", response.body.c_str());
}

void LampWebServer::handleListPresets() {
  if (presetRepository_ == nullptr) {
    server_.send(500, "application/json", "{\"error\":\"preset repository unavailable\"}");
    return;
  }

  sendPresetApiResponse(server_, handleListPresetsRequest(*presetRepository_));
}

void LampWebServer::handlePutPreset() {
  if (presetRepository_ == nullptr) {
    server_.send(500, "application/json", "{\"error\":\"preset repository unavailable\"}");
    return;
  }

  const std::string presetId = server_.arg("id").c_str();
  if (presetId.empty()) {
    server_.send(400, "application/json", "{\"error\":\"preset id is required\"}");
    return;
  }

  std::string body;
  if (!takeBody(body)) return;
  sendPresetApiResponse(server_, handlePutPresetRequest(*presetRepository_, presetId, std::move(body)));
}

void LampWebServer::handleListPlaylists() {
  if (playlistRepository_ == nullptr) {
    server_.send(500, "application/json", "{\"error\":\"playlist repository unavailable\"}");
    return;
  }

  sendPlaylistApiResponse(server_, handleListPlaylistsRequest(*playlistRepository_));
}

void LampWebServer::handlePresetByPath() {
  if (presetRepository_ == nullptr) {
    server_.send(500, "application/json", "{\"error\":\"preset repository unavailable\"}");
    return;
  }

  const std::string suffix = trimPresetPath(server_.uri().c_str());
  if (suffix.empty()) {
    server_.send(404, "application/json", "{\"error\":\"not found\"}");
    return;
  }

  const std::string activateSuffix = "/activate";
  if (suffix.size() > activateSuffix.size() &&
      suffix.compare(suffix.size() - activateSuffix.size(), activateSuffix.size(), activateSuffix) == 0) {
    if (liveProgramService_ == nullptr || pictureMemory_ == nullptr) {
      server_.send(500, "application/json", "{\"error\":\"live runtime unavailable\"}");
      return;
    }

    const std::string presetId = suffix.substr(0, suffix.size() - activateSuffix.size());
    if (server_.method() == HTTP_POST) {
      sendPresetApiResponse(server_,
                            handleActivatePresetRequest(*presetRepository_, *liveProgramService_,
                                                        *pictureMemory_, presetId));
      return;
    }
  } else {
    if (server_.method() == HTTP_GET) {
      sendPresetApiResponse(server_, handleGetPresetRequest(*presetRepository_, suffix));
      return;
    }
    if (server_.method() == HTTP_PUT) {
      std::string body;
      if (!takeBody(body)) return;
      sendPresetApiResponse(server_, handlePutPresetRequest(*presetRepository_, suffix, std::move(body)));
      return;
    }
    if (server_.method() == HTTP_DELETE) {
      sendPresetApiResponse(server_, handleDeletePresetRequest(*presetRepository_, suffix));
      return;
    }
  }

  server_.send(404, "application/json", "{\"error\":\"not found\"}");
}

void LampWebServer::handlePlaylistByPath() {
  if (playlistRepository_ == nullptr || presetRepository_ == nullptr || playlistScheduler_ == nullptr ||
      liveProgramService_ == nullptr || pictureMemory_ == nullptr) {
    server_.send(500, "application/json", "{\"error\":\"playlist services unavailable\"}");
    return;
  }

  const std::string uri = server_.uri().c_str();
  if (uri == "/api/playlists/stop" && server_.method() == HTTP_POST) {
    sendPlaylistApiResponse(server_, handleStopPlaylistRequest(*playlistScheduler_,
                                                               *liveProgramService_, *pictureMemory_));
    return;
  }

  const std::string suffix = trimPlaylistPath(uri);
  const std::string startSuffix = "/start";
  if (suffix.size() > startSuffix.size() &&
      suffix.compare(suffix.size() - startSuffix.size(), startSuffix.size(), startSuffix) == 0) {
    const std::string playlistId = suffix.substr(0, suffix.size() - startSuffix.size());
    if (server_.method() == HTTP_POST) {
      std::vector<lamp::live::Diagnostic> diagnostics;
      sendPlaylistApiResponse(server_, handleStartPlaylistRequest(
                                           *playlistRepository_, *presetRepository_, *playlistScheduler_,
                                           *liveProgramService_, *pictureMemory_, playlistId,
                                           diagnostics));
      return;
    }
  } else {
    if (server_.method() == HTTP_PUT) {
      std::string body;
      if (!takeBody(body)) return;
      sendPlaylistApiResponse(server_, handlePutPlaylistRequest(*playlistRepository_, suffix, body));
      return;
    }
    if (server_.method() == HTTP_DELETE) {
      sendPlaylistApiResponse(server_, handleDeletePlaylistRequest(*playlistRepository_, suffix));
      return;
    }
  }

  server_.send(404, "application/json", "{\"error\":\"not found\"}");
}

bool LampWebServer::takeBody(std::string& body) {
  const String text = server_.arg("plain");
  if (text.length() > lamp::config::kMaxProgramRequestBytes) {
    server_.send(413, "application/json",
                 buildRefusal("Программа длиннее " +
                              std::to_string(lamp::config::kMaxProgramRequestBytes / 1024U) +
                              " КБ и не поместится в память лампы").c_str());
    return false;
  }
  body.assign(text.c_str(), text.length());
  return true;
}

void LampWebServer::sendEmbeddedAsset(const EmbeddedAsset& asset) {
  // The browser asks every time but downloads the page again only after an update.
  if (asset.tag != nullptr) {
    server_.sendHeader("Cache-Control", "no-cache");
    server_.sendHeader("ETag", asset.tag);
  }
  if (browserHasAsset(asset, server_.header(kIfNoneMatchHeader).c_str())) {
    server_.send(304);
    return;
  }
  if (isCompressedAsset(asset)) {
    server_.sendHeader("Content-Encoding", asset.contentEncoding);
  }

  server_.send_P(200, asset.contentType, reinterpret_cast<PGM_P>(asset.data), asset.length);
}

}  // namespace lamp::web
