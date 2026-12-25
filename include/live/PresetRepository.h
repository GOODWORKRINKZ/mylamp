#pragma once

#include <string>
#include <vector>

#include "live/PresetModel.h"
#include "storage/IFileStore.h"

namespace lamp::live {

// What a list of presets shows: everything but the programs themselves.
struct PresetTitle {
  std::string id;
  std::string name;
  std::string updatedAt;
};

class PresetRepository {
 public:
  explicit PresetRepository(storage::IFileStore& fileStore);

  bool isReady() const;
  bool save(const PresetModel& preset);
  bool load(const std::string& id, PresetModel& preset) const;
  bool remove(const std::string& id);

  // Read from the files once and kept: opening every preset stops the picture for half a second.
  const std::vector<PresetTitle>& titles() const;
  // Empty when there is no such preset.
  std::string nameOf(const std::string& id) const;

 private:
  void readTitles() const;

  storage::IFileStore& fileStore_;
  mutable std::vector<PresetTitle> titles_;
  mutable bool titlesRead_ = false;
};

}  // namespace lamp::live