#include "update/ArduinoGitHubReleaseSource.h"

#include <memory>
#include <utility>

#include "update/SecureDownload.h"

namespace lamp::update {

namespace {

// GitHub does not promise any order of releases, and a dev build that failed halfway may have no
// file for this lamp: look at a few of them.
constexpr int kDevReleasePageSize = 5;
constexpr int kNotFound = 404;
constexpr int kForbidden = 403;
constexpr int kTooManyRequests = 429;

std::string buildReleaseUrl(const std::string& githubRepo, const std::string& channel) {
  const std::string baseUrl = "https://api.github.com/repos/" + githubRepo + "/releases";
  return channel == "dev"
             ? baseUrl + "?per_page=" + std::to_string(kDevReleasePageSize)
             : baseUrl + "/latest";
}

}  // namespace

ArduinoGitHubReleaseSource::ArduinoGitHubReleaseSource(std::string githubRepo)
    : githubRepo_(std::move(githubRepo)) {}

FirmwareReleaseInfo ArduinoGitHubReleaseSource::check(
    const BuildIdentity& buildIdentity, const settings::UpdateSettings& updateSettings) {
  FirmwareReleaseInfo info;
  info.channel = updateSettings.channel;

  const std::unique_ptr<SecureDownload> download(new SecureDownload());
  if (!download->open(buildReleaseUrl(githubRepo_, updateSettings.channel),
                      "application/vnd.github+json", info.error)) {
    if (download->status() == kNotFound && updateSettings.channel != "dev") {
      info.error.clear();  // The repository has no stable release yet: nothing to install.
    } else if (download->status() == kForbidden || download->status() == kTooManyRequests) {
      info.error = "github-rate-limit";
    }
    return info;
  }

  info = parser_.parse(*download, buildIdentity.version, updateSettings.channel,
                       buildIdentity.hardwareType);
  if (!download->error().empty()) {
    info = FirmwareReleaseInfo();
    info.channel = updateSettings.channel;
    info.error = download->error();
  }
  return info;
}

}  // namespace lamp::update
