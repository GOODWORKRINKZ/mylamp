#include "live/PictureMemory.h"

#include <ArduinoJson.h>

#include <utility>

#include "storage/ContentPaths.h"

namespace lamp::live {

namespace {

constexpr size_t kStructureBytes = 128;  // the texts themselves stay outside of the documents

const char* keyOf(Picture::Kind kind) {
  switch (kind) {
    case Picture::Kind::kPreset:
      return "preset";
    case Picture::Kind::kPlaylist:
      return "playlist";
    case Picture::Kind::kSource:
      return "source";
    case Picture::Kind::kNone:
      break;
  }
  return "";
}

std::string buildPictureJson(const Picture& picture) {
  StaticJsonDocument<kStructureBytes> document;
  document[keyOf(picture.kind)] = picture.content.c_str();  // points at the text, copies nothing

  std::string json;
  json.reserve(measureJson(document));
  serializeJson(document, json);
  return json;
}

Picture parsePictureJson(std::string json) {
  Picture picture;
  StaticJsonDocument<kStructureBytes> document;
  if (json.empty() || deserializeJson(document, &json[0]) != DeserializationError::Ok) {
    return picture;
  }

  for (const Picture::Kind kind :
       {Picture::Kind::kPreset, Picture::Kind::kPlaylist, Picture::Kind::kSource}) {
    const char* content = document[keyOf(kind)] | "";
    if (content[0] != '\0') {
      picture.kind = kind;
      picture.content = content;
      break;
    }
  }
  return picture;
}

}  // namespace

PictureMemory::PictureMemory(storage::IFileStore& fileStore) : fileStore_(fileStore) {}

Picture PictureMemory::recall() {
  std::string text;
  if (fileStore_.readText(storage::kPictureTrialPath, text)) {
    fileStore_.remove(storage::kPictureTrialPath);
    return Picture();
  }

  if (!fileStore_.readText(storage::kLastPicturePath, text)) {
    return Picture();
  }
  Picture picture = parsePictureJson(std::move(text));
  if (picture.kind == Picture::Kind::kNone ||
      !fileStore_.writeText(storage::kPictureTrialPath, "1")) {
    return Picture();
  }

  onTrial_ = true;
  counting_ = false;
  return picture;
}

void PictureMemory::choose(Picture picture) {
  chosen_ = std::move(picture);
  counting_ = false;
}

void PictureMemory::tick(uint32_t nowMs) {
  if (chosen_.kind == Picture::Kind::kNone && !onTrial_) {
    return;
  }
  if (!counting_) {
    counting_ = true;
    sinceMs_ = nowMs;
    return;
  }
  if (nowMs - sinceMs_ >= kSettledMs) {
    settle();
  }
}

void PictureMemory::settle() {
  counting_ = false;
  if (chosen_.kind != Picture::Kind::kNone) {
    const std::string json = buildPictureJson(chosen_);
    chosen_ = Picture();  // makes room for the text it is compared with
    std::string written;
    if (!fileStore_.readText(storage::kLastPicturePath, written) || written != json) {
      written = std::string();
      fileStore_.writeText(storage::kLastPicturePath, json);
    }
  }
  if (onTrial_) {
    fileStore_.remove(storage::kPictureTrialPath);
    onTrial_ = false;
  }
}

}  // namespace lamp::live
