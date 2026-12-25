#include "update/FirmwareUploadSession.h"

#include <string.h>

#include <algorithm>

namespace lamp::update {

bool FirmwareUploadSession::begin(size_t fileSize, std::string& error) {
  abort();
  error.clear();
  if (fileSize == 0) {
    error = "upload-size-missing";
    return false;
  }

  inspector_.reset();
  fileSize_ = fileSize;
  heldLength_ = 0;
  stage_ = Stage::kHeader;
  return true;
}

bool FirmwareUploadSession::write(const uint8_t* data, size_t length, std::string& error) {
  if (stage_ == Stage::kIdle) {
    error = "upload-not-started";
    return false;
  }

  inspector_.feed(data, length);

  if (stage_ == Stage::kHeader) {
    const size_t held = std::min(length, sizeof(held_) - heldLength_);
    memcpy(held_ + heldLength_, data, held);
    heldLength_ += held;
    data += held;
    length -= held;
    if (!inspector_.headerComplete()) {
      return true;
    }

    if (const char* headerError = inspector_.headerError()) {
      return fail(headerError, error);
    }
    if (!writer_.begin(fileSize_, error) || !writer_.write(held_, heldLength_, error)) {
      return fail(nullptr, error);
    }
    stage_ = Stage::kBody;
  }

  return writer_.write(data, length, error) || fail(nullptr, error);
}

bool FirmwareUploadSession::finish(std::string& error) {
  if (stage_ == Stage::kIdle) {
    error = "upload-not-started";
    return false;
  }
  if (stage_ == Stage::kHeader) {
    return fail(heldLength_ == 0 ? "upload-empty" : "firmware-bad-header", error);
  }
  if (!inspector_.hardwareMarkFound()) {
    return fail("firmware-other-hardware", error);
  }

  if (!writer_.finish(std::string(), error)) {
    return fail(nullptr, error);
  }
  stage_ = Stage::kIdle;
  return true;
}

void FirmwareUploadSession::abort() {
  if (stage_ == Stage::kBody) {
    writer_.abort();
  }
  stage_ = Stage::kIdle;
}

// `code` nullptr: `error` already says what went wrong.
bool FirmwareUploadSession::fail(const char* code, std::string& error) {
  if (code != nullptr) {
    error = code;
  }
  abort();
  return false;
}

}  // namespace lamp::update
