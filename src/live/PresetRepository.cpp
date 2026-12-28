#include "live/PresetRepository.h"

#include <algorithm>
#include <utility>

#include "live/PresetJson.h"
#include "storage/ContentPaths.h"

namespace lamp::live {

namespace {

std::vector<PresetTitle>::iterator findTitle(std::vector<PresetTitle>& titles,
                                             const std::string& id) {
  return std::find_if(titles.begin(), titles.end(),
                      [&id](const PresetTitle& title) { return title.id == id; });
}

}  // namespace

PresetRepository::PresetRepository(storage::IFileStore& fileStore) : fileStore_(fileStore) {}

bool PresetRepository::isReady() const {
  return fileStore_.isReady();
}

bool PresetRepository::save(const PresetModel& preset) {
  if (!isReady()) {
    return false;
  }

  if (!fileStore_.writeText(storage::presetPath(preset.id), buildPresetJson(preset))) {
    return false;
  }

  if (titlesRead_) {
    const PresetTitle title{preset.id, preset.name, preset.updatedAt};
    const auto known = findTitle(titles_, preset.id);
    if (known == titles_.end()) {
      titles_.push_back(title);
    } else {
      *known = title;
    }
  }
  return true;
}

bool PresetRepository::load(const std::string& id, PresetModel& preset) const {
  if (!isReady()) {
    return false;
  }

  std::string json;
  if (!fileStore_.readText(storage::presetPath(id), json)) {
    return false;
  }

  return parsePresetJson(std::move(json), preset);
}

bool PresetRepository::remove(const std::string& id) {
  if (!isReady() || !fileStore_.remove(storage::presetPath(id))) {
    return false;
  }

  const auto known = findTitle(titles_, id);
  if (known != titles_.end()) {
    titles_.erase(known);
  }
  return true;
}

const std::vector<PresetTitle>& PresetRepository::titles() const {
  if (!titlesRead_ && isReady()) {
    readTitles();
  }
  return titles_;
}

std::string PresetRepository::nameOf(const std::string& id) const {
  for (const PresetTitle& title : titles()) {
    if (title.id == id) {
      return title.name;
    }
  }
  return "";
}

void PresetRepository::readTitles() const {
  titlesRead_ = true;
  for (const std::string& path : fileStore_.list("/presets/")) {
    std::string json;
    PresetTitle title;
    if (fileStore_.readText(path, json) && parsePresetTitleJson(std::move(json), title)) {
      titles_.push_back(std::move(title));
    }
  }
}

}  // namespace lamp::live
