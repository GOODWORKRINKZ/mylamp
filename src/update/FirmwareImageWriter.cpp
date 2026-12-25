#include "update/FirmwareImageWriter.h"

#include <Arduino.h>
#include <Update.h>

#include <utility>

#include "update/RunningImage.h"

namespace lamp::update {

namespace {

std::string toHexDigest(const unsigned char* digest, size_t length) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string encoded;
  encoded.reserve(length * 2);

  for (size_t index = 0; index < length; ++index) {
    encoded.push_back(kHex[(digest[index] >> 4) & 0x0F]);
    encoded.push_back(kHex[digest[index] & 0x0F]);
  }

  return encoded;
}

const char* describeUpdateError(const char* fallback) {
  switch (Update.getError()) {
    case UPDATE_ERROR_SIZE:
    case UPDATE_ERROR_SPACE:
      return "firmware-too-large";
    default:
      return fallback;
  }
}

}  // namespace

FirmwareImageWriter::~FirmwareImageWriter() {
  abort();
}

void FirmwareImageWriter::setProgressCallback(ProgressCallback callback) {
  onProgress_ = std::move(callback);
}

bool FirmwareImageWriter::begin(size_t expectedSize, std::string& error) {
  abort();
  error.clear();

  // The slot about to be overwritten holds the firmware the bootloader would return to. Whoever
  // asks for an update has reached the lamp, so the running image has proved itself.
  keepRunningImage();

  if (!Update.begin(expectedSize > 0 ? expectedSize : UPDATE_SIZE_UNKNOWN)) {
    error = describeUpdateError("ota-begin-failed");
    return false;
  }

  mbedtls_sha256_init(&sha256_);
  mbedtls_sha256_starts_ret(&sha256_, 0);
  expectedSize_ = expectedSize;
  written_ = 0;
  writing_ = true;
  return true;
}

bool FirmwareImageWriter::write(const uint8_t* data, size_t length, std::string& error) {
  if (!writing_) {
    error = "ota-not-started";
    return false;
  }
  if (length == 0) {
    return true;
  }

  // Update takes a mutable pointer but only reads through it.
  if (Update.write(const_cast<uint8_t*>(data), length) != length) {
    return fail(describeUpdateError("ota-write-failed"), error);
  }
  mbedtls_sha256_update_ret(&sha256_, data, length);
  written_ += length;

  if (onProgress_) {
    onProgress_(written_, expectedSize_);
  }
  return true;
}

bool FirmwareImageWriter::finish(const std::string& expectedSha256, std::string& error) {
  if (!writing_) {
    error = "ota-not-started";
    return false;
  }

  if (written_ == 0 || (expectedSize_ > 0 && written_ != expectedSize_)) {
    return fail("ota-write-incomplete", error);
  }

  unsigned char digest[32];
  mbedtls_sha256_finish_ret(&sha256_, digest);
  if (!expectedSha256.empty() && toHexDigest(digest, sizeof(digest)) != expectedSha256) {
    return fail("checksum-mismatch", error);
  }

  // Reads the whole image back and checks the hash inside it before selecting it for boot.
  if (!Update.end(expectedSize_ == 0)) {
    return fail("ota-end-failed", error);
  }

  mbedtls_sha256_free(&sha256_);
  writing_ = false;
  return true;
}

void FirmwareImageWriter::abort() {
  if (!writing_) {
    return;
  }
  Update.abort();
  mbedtls_sha256_free(&sha256_);
  writing_ = false;
}

bool FirmwareImageWriter::fail(const char* code, std::string& error) {
  error = code;
  Serial.printf("update: %s after %u bytes (%s)\n", code, static_cast<unsigned>(written_),
                Update.errorString());
  abort();
  return false;
}

}  // namespace lamp::update
