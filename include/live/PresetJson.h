#pragma once

#include <string>

#include "live/PresetModel.h"

namespace lamp::live {

// A program may be 20 KB long, and the lamp has room for a few such texts at once and no more.
// So nothing here is copied without need: hand the JSON over with std::move() and it is read in
// its own memory.
std::string buildPresetJson(const PresetModel& preset);
bool parsePresetJson(std::string json, PresetModel& preset);
// What somebody sends to be saved under this id. The id inside the text does not matter.
bool parsePresetRequestJson(std::string json, const std::string& id, PresetModel& preset);
// Everything but the program.
bool parsePresetTitleJson(std::string json, PresetTitle& title);

}  // namespace lamp::live
