#include "update/Esp32FirmwareInstaller.h"

#include <memory>

#include "update/ChecksumFileParser.h"
#include "update/SecureDownload.h"

namespace lamp::update {

namespace {

constexpr const char* kAnyContent = "application/octet-stream";
// "<64 hex digits>  <file name>" and then some.
constexpr size_t kMaxChecksumFileLength = 512;
constexpr size_t kTransferBufferLength = 4096;

bool fetchChecksum(const FirmwareReleaseInfo& release, std::string& sha256, std::string& error) {
  const std::unique_ptr<SecureDownload> download(new SecureDownload());
  if (!download->open(release.checksumUrl, kAnyContent, error)) {
    return false;
  }

  std::string payload(kMaxChecksumFileLength, '\0');
  payload.resize(download->readBytes(&payload[0], payload.size()));
  if (!download->error().empty()) {
    error = download->error();
    return false;
  }

  const ParsedChecksumFile parsed = parseChecksumFile(payload, release.assetName);
  if (!parsed.valid) {
    error = parsed.error;
    return false;
  }
  sha256 = parsed.sha256;
  return true;
}

}  // namespace

bool Esp32FirmwareInstaller::install(const FirmwareReleaseInfo& release, std::string& error) {
  error.clear();

  if (release.assetUrl.empty() || release.assetName.empty()) {
    error = "missing-asset-url";
    return false;
  }

  if (release.checksumUrl.empty()) {
    error = "missing-checksum-url";
    return false;
  }

  std::string sha256;
  if (!fetchChecksum(release, sha256, error)) {
    return false;
  }

  const std::unique_ptr<SecureDownload> download(new SecureDownload());
  if (!download->open(release.assetUrl, kAnyContent, error) ||
      !writer_.begin(download->contentLength(), error)) {
    return false;
  }

  const std::unique_ptr<uint8_t[]> buffer(new uint8_t[kTransferBufferLength]);
  while (true) {
    const int count = download->readSome(buffer.get(), kTransferBufferLength);
    if (count == 0) {
      break;
    }
    if (count < 0) {
      error = download->error();
      writer_.abort();
      return false;
    }
    if (!writer_.write(buffer.get(), static_cast<size_t>(count), error)) {
      return false;
    }
  }

  return writer_.finish(sha256, error);
}

}  // namespace lamp::update
