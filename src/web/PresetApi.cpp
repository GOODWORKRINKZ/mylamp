#include "web/PresetApi.h"

#include <ArduinoJson.h>

#include <utility>

#include "live/PresetJson.h"

namespace lamp::web {

namespace {

PresetApiResponse makeJsonResponse(int statusCode, std::string body) {
  PresetApiResponse response;
  response.statusCode = statusCode;
  response.body = std::move(body);
  return response;
}

PresetApiResponse makeErrorResponse(int statusCode, const char* message) {
  StaticJsonDocument<256> document;
  document["error"] = message;

  std::string body;
  serializeJson(document, body);
  return makeJsonResponse(statusCode, body);
}

std::string buildPresetListJson(const std::vector<lamp::live::PresetTitle>& titles) {
  // Pointers to the texts, not copies: the document is gone before the titles are.
  DynamicJsonDocument document(JSON_OBJECT_SIZE(1) + JSON_ARRAY_SIZE(titles.size()) +
                               titles.size() * JSON_OBJECT_SIZE(3));
  JsonArray items = document.createNestedArray("items");
  for (const lamp::live::PresetTitle& title : titles) {
    JsonObject item = items.createNestedObject();
    item["id"] = title.id.c_str();
    item["name"] = title.name.c_str();
    item["updatedAt"] = title.updatedAt.c_str();
  }

  std::string json;
  serializeJson(document, json);
  return json;
}

std::string buildPresetActivationJson(const lamp::live::runtime::LiveProgramState& state) {
  StaticJsonDocument<256> document;
  document["ok"] = state.active;
  document["activePresetId"] = state.activePresetId;
  document["temporary"] = state.temporary;
  document["autoplayActive"] = state.autoplayActive;

  std::string json;
  serializeJson(document, json);
  return json;
}

}  // namespace

PresetApiResponse handleListPresetsRequest(const lamp::live::PresetRepository& repository) {
  if (!repository.isReady()) {
    return makeErrorResponse(503, "storage unavailable");
  }

  return makeJsonResponse(200, buildPresetListJson(repository.titles()));
}

PresetApiResponse handleGetPresetRequest(const lamp::live::PresetRepository& repository,
                                         const std::string& presetId) {
  if (!repository.isReady()) {
    return makeErrorResponse(503, "storage unavailable");
  }

  lamp::live::PresetModel preset;
  if (!repository.load(presetId, preset)) {
    return makeErrorResponse(404, "preset not found");
  }

  return makeJsonResponse(200, lamp::live::buildPresetJson(preset));
}

PresetApiResponse handlePutPresetRequest(lamp::live::PresetRepository& repository,
                                         const std::string& presetId, std::string body) {
  if (!repository.isReady()) {
    return makeErrorResponse(503, "storage unavailable");
  }

  lamp::live::PresetModel preset;
  if (!lamp::live::parsePresetRequestJson(std::move(body), presetId, preset)) {
    return makeErrorResponse(400, "invalid preset payload");
  }
  if (!repository.save(preset)) {
    return makeErrorResponse(500, "failed to save preset");
  }

  return makeJsonResponse(200, lamp::live::buildPresetJson(preset));
}

PresetApiResponse handleDeletePresetRequest(lamp::live::PresetRepository& repository,
                                            const std::string& presetId) {
  if (!repository.isReady()) {
    return makeErrorResponse(503, "storage unavailable");
  }

  if (!repository.remove(presetId)) {
    return makeErrorResponse(404, "preset not found");
  }

  return makeJsonResponse(200, "{\"ok\":true}");
}

PresetApiResponse handleActivatePresetRequest(
    const lamp::live::PresetRepository& repository,
    lamp::live::runtime::LiveProgramService& runtimeService,
    lamp::live::PictureMemory& pictureMemory, const std::string& presetId) {
  if (!repository.isReady()) {
    return makeErrorResponse(503, "storage unavailable");
  }

  lamp::live::PresetModel preset;
  if (!repository.load(presetId, preset)) {
    return makeErrorResponse(404, "preset not found");
  }

  std::vector<lamp::live::Diagnostic> diagnostics;
  if (!runtimeService.activatePreset(preset, diagnostics)) {
    return makeErrorResponse(400, "preset source failed to compile");
  }

  pictureMemory.choose({lamp::live::Picture::Kind::kPreset, presetId});
  return makeJsonResponse(200, buildPresetActivationJson(runtimeService.state()));
}

}  // namespace lamp::web
