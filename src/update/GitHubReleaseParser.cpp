#include "update/GitHubReleaseParser.h"

#include <cstdlib>

#include <ArduinoJson.h>

#include <tuple>

#include "AppConfig.h"

namespace lamp::update {

namespace {

// Only the filtered fields are kept: five releases with six files each take about 10 KB.
constexpr size_t kReleaseDocumentCapacity = 16 * 1024;
constexpr size_t kFilterCapacity = 768;

class TextReader final : public IByteReader {
 public:
  explicit TextReader(const char* text) : position_(text) {}

  int read() override {
    return *position_ == '\0' ? -1 : static_cast<unsigned char>(*position_++);
  }

  size_t readBytes(char* buffer, size_t length) override {
    size_t count = 0;
    while (count < length && *position_ != '\0') {
      buffer[count++] = *position_++;
    }
    return count;
  }

 private:
  const char* position_;
};

std::string readString(JsonVariantConst value) {
  const char* text = value.is<const char*>() ? value.as<const char*>() : nullptr;
  return text == nullptr ? std::string() : std::string(text);
}

// GitHub answers with ~6 KB per release (authors, download counters, notes); the lamp needs
// four fields of a release and two of a file.
template <typename TRelease>
void keepWantedFields(TRelease release) {
  release["tag_name"] = true;
  release["draft"] = true;
  release["prerelease"] = true;
  release["published_at"] = true;
  release["assets"][0]["name"] = true;
  release["assets"][0]["browser_download_url"] = true;
}

bool isReleaseEligible(JsonObjectConst release, bool stableChannel) {
  const bool isDraft = release["draft"] | false;
  if (isDraft) {
    return false;
  }

  const bool isPrerelease = release["prerelease"] | false;
  const std::string tagName = readString(release["tag_name"]);
  if (stableChannel) {
    return !isPrerelease && !tagName.empty() && tagName[0] == 'v';
  }

  return isPrerelease && tagName.rfind("dev-", 0) == 0;
}

// The application image alone. "-full.bin" and "-update.bin" of the same release start at
// other flash offsets and must never be written into an OTA slot.
std::string applicationAssetName(const std::string& hardwareType, const std::string& version,
                                 bool stableChannel) {
  return std::string(config::kProductName) + "-" + hardwareType + "-" + version +
         (stableChannel ? "-release.bin" : ".bin");
}

bool isStableChannel(const std::string& channel) {
  return channel != "dev";
}

bool tryParseSemverCore(const std::string& value, int& major, int& minor, int& patch) {
  std::string normalized = value;
  if (!normalized.empty() && normalized[0] == 'v') {
    normalized.erase(0, 1);
  }

  const size_t suffix = normalized.find('-');
  if (suffix != std::string::npos) {
    normalized = normalized.substr(0, suffix);
  }

  const size_t dot1 = normalized.find('.');
  const size_t dot2 = dot1 == std::string::npos ? std::string::npos : normalized.find('.', dot1 + 1);
  if (dot1 == std::string::npos || dot2 == std::string::npos) {
    return false;
  }

  // strtol instead of std::stoi: the firmware is built without C++ exceptions.
  const auto parseComponent = [](const std::string& text, int& out) {
    if (text.empty()) return false;
    char* end = nullptr;
    const long parsed = std::strtol(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != '\0' || parsed < 0 || parsed > 100000L) return false;
    out = static_cast<int>(parsed);
    return true;
  };
  return parseComponent(normalized.substr(0, dot1), major) &&
         parseComponent(normalized.substr(dot1 + 1, dot2 - dot1 - 1), minor) &&
         parseComponent(normalized.substr(dot2 + 1), patch);
}

bool isNewerStableVersion(const std::string& currentVersion, const std::string& candidateVersion) {
  int currentMajor = 0;
  int currentMinor = 0;
  int currentPatch = 0;
  int candidateMajor = 0;
  int candidateMinor = 0;
  int candidatePatch = 0;

  if (!tryParseSemverCore(currentVersion, currentMajor, currentMinor, currentPatch) ||
      !tryParseSemverCore(candidateVersion, candidateMajor, candidateMinor, candidatePatch)) {
    return candidateVersion != currentVersion;
  }

  return std::tie(candidateMajor, candidateMinor, candidatePatch) >
         std::tie(currentMajor, currentMinor, currentPatch);
}

// "[dev-]<branch>-<sha>[-YYYYMMDD-HHMMSS]": what was built and, when it was built by CI, when.
struct DevVersion {
  std::string source;
  std::string builtAt;
};

DevVersion splitDevVersion(const std::string& version) {
  static constexpr char kStampShape[] = "-########-######";
  constexpr size_t kStampLength = sizeof(kStampShape) - 1U;

  DevVersion parts;
  parts.source = version.rfind("dev-", 0) == 0 ? version.substr(4) : version;
  if (parts.source.size() <= kStampLength) {
    return parts;
  }

  const size_t start = parts.source.size() - kStampLength;
  for (size_t index = 0; index < kStampLength; ++index) {
    const char actual = parts.source[start + index];
    const bool fits = kStampShape[index] == '#' ? (actual >= '0' && actual <= '9')
                                                : actual == kStampShape[index];
    if (!fits) {
      return parts;
    }
  }

  parts.builtAt = parts.source.substr(start + 1U);
  parts.source.erase(start);
  return parts;
}

bool isNewerDevVersion(const std::string& currentVersion, const std::string& candidateVersion) {
  const DevVersion current = splitDevVersion(currentVersion);
  const DevVersion candidate = splitDevVersion(candidateVersion);
  if (candidate.source == current.source) {
    return false;
  }

  // Without a build time on both sides there is nothing to compare: a stable or a locally built
  // image on the dev channel is offered the newest dev build.
  if (candidate.builtAt.empty() || current.builtAt.empty()) {
    return true;
  }
  return candidate.builtAt > current.builtAt;
}

FirmwareReleaseInfo describeRelease(JsonObjectConst release, const std::string& channel,
                                    const std::string& hardwareType) {
  FirmwareReleaseInfo info;
  info.channel = channel;
  info.version = readString(release["tag_name"]);
  info.publishedAt = readString(release["published_at"]);

  const std::string wanted =
      applicationAssetName(hardwareType, info.version, isStableChannel(channel));
  for (JsonObjectConst asset : release["assets"].as<JsonArrayConst>()) {
    const std::string name = readString(asset["name"]);
    if (name == wanted) {
      info.assetName = name;
      info.assetUrl = readString(asset["browser_download_url"]);
    } else if (name == wanted + ".sha256") {
      info.checksumUrl = readString(asset["browser_download_url"]);
    }
  }

  info.available = !info.assetUrl.empty();
  if (!info.available) {
    info.error = "missing-hardware-asset";
  }
  return info;
}

bool isNewerThanCurrent(const std::string& currentVersion, const std::string& candidateVersion,
                        bool stableChannel) {
  return stableChannel ? isNewerStableVersion(currentVersion, candidateVersion)
                       : isNewerDevVersion(currentVersion, candidateVersion);
}

// An installable build beats one without a file for this hardware; between equals the later
// publication wins (ISO 8601 stamps compare as text), and GitHub's own order settles a tie.
bool isBetter(const FirmwareReleaseInfo& candidate, const FirmwareReleaseInfo& best) {
  if (best.version.empty()) {
    return true;
  }
  if (candidate.available != best.available) {
    return candidate.available;
  }
  return candidate.publishedAt > best.publishedAt;
}

void consider(JsonObjectConst release, const std::string& currentVersion,
              const std::string& channel, const std::string& hardwareType,
              FirmwareReleaseInfo& best) {
  const bool stableChannel = isStableChannel(channel);
  if (!isReleaseEligible(release, stableChannel) ||
      !isNewerThanCurrent(currentVersion, readString(release["tag_name"]), stableChannel)) {
    return;
  }

  const FirmwareReleaseInfo candidate = describeRelease(release, channel, hardwareType);
  if (isBetter(candidate, best)) {
    best = candidate;
  }
}

const char* describeFailure(DeserializationError error) {
  switch (error.code()) {
    case DeserializationError::IncompleteInput:
      return "release-list-incomplete";
    case DeserializationError::NoMemory:
      return "release-list-too-large";
    default:
      return "invalid-payload";
  }
}

}  // namespace

FirmwareReleaseInfo GitHubReleaseParser::parse(IByteReader& payload,
                                               const std::string& currentVersion,
                                               const std::string& channel,
                                               const std::string& hardwareType) const {
  FirmwareReleaseInfo best;
  best.channel = channel;

  const bool expectsList = !isStableChannel(channel);
  StaticJsonDocument<kFilterCapacity> filter;
  if (expectsList) {
    keepWantedFields(filter[0]);
  } else {
    keepWantedFields(filter.to<JsonObject>());
  }

  DynamicJsonDocument document(kReleaseDocumentCapacity);
  const DeserializationError error =
      deserializeJson(document, payload, DeserializationOption::Filter(filter));
  if (error) {
    best.error = describeFailure(error);
    return best;
  }

  if (expectsList ? !document.is<JsonArray>() : !document.is<JsonObject>()) {
    best.error = "invalid-payload";
    return best;
  }

  if (expectsList) {
    for (JsonObjectConst release : document.as<JsonArrayConst>()) {
      consider(release, currentVersion, channel, hardwareType, best);
    }
  } else {
    consider(document.as<JsonObjectConst>(), currentVersion, channel, hardwareType, best);
  }
  return best;
}

FirmwareReleaseInfo GitHubReleaseParser::parse(const char* payload,
                                               const std::string& currentVersion,
                                               const std::string& channel,
                                               const std::string& hardwareType) const {
  TextReader reader(payload == nullptr ? "" : payload);
  return parse(reader, currentVersion, channel, hardwareType);
}

}  // namespace lamp::update
