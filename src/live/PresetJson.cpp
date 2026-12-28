#include "live/PresetJson.h"

#include <ArduinoJson.h>

#include <utility>

namespace lamp::live {

namespace {

// The texts stay outside of the document: this is room for its structure alone.
constexpr size_t kStructureBytes = 1024;

bool readRequiredString(JsonVariantConst variant, std::string& output) {
  if (!variant.is<const char*>()) {
    return false;
  }

  output = variant.as<const char*>();
  return !output.empty();
}

bool readOptionalString(JsonObjectConst root, const char* key, std::string& output) {
  if (root.containsKey(key) && !root[key].is<const char*>()) {
    return false;
  }

  output = root[key] | "";
  return true;
}

// The document points into `json` and must not outlive it.
bool readInPlace(std::string& json, JsonDocument& document) {
  return !json.empty() && deserializeJson(document, &json[0]) == DeserializationError::Ok;
}

bool readContent(JsonObjectConst root, PresetModel& preset) {
  if (!readRequiredString(root["name"], preset.name) || !readRequiredString(root["source"], preset.source) ||
      !readOptionalString(root, "createdAt", preset.createdAt) ||
      !readOptionalString(root, "updatedAt", preset.updatedAt)) {
    return false;
  }

  for (JsonVariantConst tag : root["tags"].as<JsonArrayConst>()) {
    if (!tag.is<const char*>()) {
      return false;
    }
    preset.tags.push_back(tag.as<const char*>());
  }

  JsonVariantConst brightnessCap = root["options"]["brightnessCap"];
  if (!brightnessCap.isNull() && !brightnessCap.is<float>()) {
    return false;
  }
  preset.options.brightnessCap = brightnessCap | 1.0f;
  return true;
}

}  // namespace

std::string buildPresetJson(const PresetModel& preset) {
  DynamicJsonDocument document(kStructureBytes + JSON_ARRAY_SIZE(preset.tags.size()));
  document["id"] = preset.id.c_str();
  document["name"] = preset.name.c_str();
  document["source"] = preset.source.c_str();
  document["createdAt"] = preset.createdAt.c_str();
  document["updatedAt"] = preset.updatedAt.c_str();

  JsonArray tags = document.createNestedArray("tags");
  for (const std::string& tag : preset.tags) {
    tags.add(tag.c_str());
  }

  JsonObject options = document.createNestedObject("options");
  options["brightnessCap"] = preset.options.brightnessCap;

  std::string json;
  json.reserve(measureJson(document));  // a string that grows step by step takes twice as much
  serializeJson(document, json);
  return json;
}

bool parsePresetJson(std::string json, PresetModel& preset) {
  DynamicJsonDocument document(kStructureBytes);
  if (!readInPlace(json, document)) {
    return false;
  }

  PresetModel parsed;
  const JsonObjectConst root = document.as<JsonObjectConst>();
  if (!readRequiredString(root["id"], parsed.id) || !readContent(root, parsed)) {
    return false;
  }

  preset = std::move(parsed);
  return true;
}

bool parsePresetRequestJson(std::string json, const std::string& id, PresetModel& preset) {
  DynamicJsonDocument document(kStructureBytes);
  PresetModel parsed;
  parsed.id = id;
  if (!readInPlace(json, document) || !readContent(document.as<JsonObjectConst>(), parsed)) {
    return false;
  }

  preset = std::move(parsed);
  return true;
}

bool parsePresetTitleJson(std::string json, PresetTitle& title) {
  DynamicJsonDocument document(kStructureBytes);
  if (!readInPlace(json, document)) {
    return false;
  }

  PresetTitle parsed;
  const JsonObjectConst root = document.as<JsonObjectConst>();
  if (!readRequiredString(root["id"], parsed.id) || !readRequiredString(root["name"], parsed.name) ||
      !root["source"].is<const char*>() || !readOptionalString(root, "updatedAt", parsed.updatedAt)) {
    return false;
  }

  title = std::move(parsed);
  return true;
}

}  // namespace lamp::live
