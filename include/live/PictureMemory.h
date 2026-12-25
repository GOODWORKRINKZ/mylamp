#pragma once

#include <stdint.h>

#include <string>
#include <utility>

#include "storage/IFileStore.h"

namespace lamp::live {

// What the lamp was asked to show.
struct Picture {
  enum class Kind : uint8_t {
    kNone,      // nothing yet
    kPreset,    // `content` is the id of a preset
    kPlaylist,  // ... of a playlist
    kSource,    // ... a program in Lux that is saved nowhere else
  };

  Picture() = default;
  Picture(Kind kindOfPicture, std::string itsContent)
      : kind(kindOfPicture), content(std::move(itsContent)) {}

  Kind kind = Kind::kNone;
  std::string content;
};

// Brings back after a power cut what the lamp was showing before it.
class PictureMemory {
 public:
  // A picture is written down when it has stayed for this long: skimming through pictures would
  // wear the flash out. A start has succeeded when the picture has been on for as long.
  static constexpr uint32_t kSettledMs = 10UL * 1000UL;

  explicit PictureMemory(storage::IFileStore& fileStore);

  // At start: what to show, kNone for the factory picture. That is also the answer when the lamp
  // restarted before the picture had settled the last time: too bright a one pulls the supply
  // down, a faulty one crashes the firmware, and the lamp would go on restarting for ever. The
  // start after that tries the picture again.
  Picture recall();

  // Somebody asked for another picture.
  void choose(Picture picture);

  // From the main loop.
  void tick(uint32_t nowMs);

 private:
  void settle();

  storage::IFileStore& fileStore_;
  Picture chosen_;         // not written down yet
  bool onTrial_ = false;   // the mark of an unfinished start is in the file store
  bool counting_ = false;  // `sinceMs_` is set
  uint32_t sinceMs_ = 0;
};

}  // namespace lamp::live
