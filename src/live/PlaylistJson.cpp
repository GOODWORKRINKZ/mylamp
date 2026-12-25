#include "live/PlaylistJson.h"

#include <ArduinoJson.h>

#include "live/JsonCapacity.h"

namespace lamp::live {

namespace {

bool readRequiredString(JsonVariantConst variant, std::string& output) {
  if (!variant.is<const char*>()) {
    return false;
  }

  output = variant.as<const char*>();
  return !output.empty();
}

}  // namespace

size_t capacityOfPlaylist(const PlaylistModel& playlist) {
  return JSON_OBJECT_SIZE(4) + JSON_ARRAY_SIZE(playlist.entries.size()) +
         playlist.entries.size() * JSON_OBJECT_SIZE(3);
}

void describePlaylist(const PlaylistModel& playlist, JsonObject output) {
  // Pointers to the texts, not copies: the document is gone before the playlist is.
  output["id"] = playlist.id.c_str();
  output["name"] = playlist.name.c_str();
  output["repeat"] = playlist.repeat;

  JsonArray entries = output.createNestedArray("entries");
  for (const PlaylistEntry& entry : playlist.entries) {
    JsonObject jsonEntry = entries.createNestedObject();
    jsonEntry["presetId"] = entry.presetId.c_str();
    jsonEntry["durationSec"] = entry.durationSec;
    jsonEntry["enabled"] = entry.enabled;
  }
}

std::string buildPlaylistJson(const PlaylistModel& playlist) {
  DynamicJsonDocument document(capacityOfPlaylist(playlist));
  describePlaylist(playlist, document.to<JsonObject>());

  std::string json;
  serializeJson(document, json);
  return json;
}

bool parsePlaylistJson(const std::string& json, PlaylistModel& playlist) {
  DynamicJsonDocument document(capacityToParse(json));
  if (deserializeJson(document, json) != DeserializationError::Ok) {
    return false;
  }

  JsonObjectConst root = document.as<JsonObjectConst>();
  PlaylistModel parsed;
  if (!readRequiredString(root["id"], parsed.id) || !readRequiredString(root["name"], parsed.name) ||
      !root["repeat"].is<bool>()) {
    return false;
  }

  parsed.repeat = root["repeat"].as<bool>();

  JsonArrayConst entries = root["entries"].as<JsonArrayConst>();
  if (entries.isNull()) {
    return false;
  }

  for (JsonObjectConst jsonEntry : entries) {
    PlaylistEntry entry;
    if (!readRequiredString(jsonEntry["presetId"], entry.presetId) ||
        !jsonEntry["durationSec"].is<uint32_t>()) {
      return false;
    }

    entry.durationSec = jsonEntry["durationSec"].as<uint32_t>();
    entry.enabled = jsonEntry["enabled"] | true;
    parsed.entries.push_back(entry);
  }

  playlist = parsed;
  return true;
}

}  // namespace lamp::live