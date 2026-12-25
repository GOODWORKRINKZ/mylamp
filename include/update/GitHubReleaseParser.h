#pragma once

#include <string>

#include "update/FirmwareReleaseInfo.h"
#include "update/IByteReader.h"

namespace lamp::update {

// Picks the release this lamp should install out of GitHub's answer:
//   stable - one object, /releases/latest;
//   dev    - an array, /releases?per_page=N, where the newest suitable build wins.
// `available` is set only for a build that is newer than `currentVersion` and has a file for
// `hardwareType`. A newer build without such a file is reported as "missing-hardware-asset".
class GitHubReleaseParser {
 public:
  FirmwareReleaseInfo parse(IByteReader& payload, const std::string& currentVersion,
                            const std::string& channel, const std::string& hardwareType) const;
  FirmwareReleaseInfo parse(const char* payload, const std::string& currentVersion,
                            const std::string& channel, const std::string& hardwareType) const;
};

}  // namespace lamp::update
