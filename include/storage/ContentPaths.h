#pragma once

#include <string>

namespace lamp::storage {

static constexpr char kPresetsDirectory[] = "/presets";
static constexpr char kPlaylistsDirectory[] = "/playlists";
static constexpr char kLastPicturePath[] = "/last_picture.json";
static constexpr char kPictureTrialPath[] = "/picture_trial";

inline std::string presetPath(const std::string& presetId) {
  return std::string(kPresetsDirectory) + "/" + presetId + ".json";
}

inline std::string playlistPath(const std::string& playlistId) {
  return std::string(kPlaylistsDirectory) + "/" + playlistId + ".json";
}

}  // namespace lamp::storage