#pragma once

#include <ArduinoJson.h>

#include <string>

#include "live/PlaylistModel.h"

namespace lamp::live {

// Room for `describePlaylist`, which writes the playlist into a larger document.
size_t capacityOfPlaylist(const PlaylistModel& playlist);
// The playlist has to outlive the document: its texts are not copied.
void describePlaylist(const PlaylistModel& playlist, JsonObject output);

std::string buildPlaylistJson(const PlaylistModel& playlist);
bool parsePlaylistJson(const std::string& json, PlaylistModel& playlist);

}  // namespace lamp::live