#include "storage/LittleFsFileStore.h"

#include <FS.h>

namespace lamp::storage {

namespace {

std::string parentDirectoryForPath(const std::string& path) {
  const std::string::size_type lastSlash = path.find_last_of('/');
  if (lastSlash == std::string::npos || lastSlash == 0) {
    return "/";
  }

  return path.substr(0, lastSlash);
}

}  // namespace

LittleFsFileStore::LittleFsFileStore(fs::FS& filesystem) : filesystem_(filesystem) {}

void LittleFsFileStore::setReady(bool ready) {
  ready_ = ready;
}

bool LittleFsFileStore::isReady() const {
  return ready_;
}

bool LittleFsFileStore::writeText(const std::string& path, const std::string& content) {
  if (!ready_) {
    return false;
  }

  if (!ensureParentDirectory(path)) {
    return false;
  }

  File file = filesystem_.open(path.c_str(), FILE_WRITE);
  if (!file) {
    return false;
  }

  const size_t bytesWritten = file.print(content.c_str());
  file.close();
  return bytesWritten == content.length();
}

bool LittleFsFileStore::readText(const std::string& path, std::string& content) const {
  if (!ready_) {
    return false;
  }

  File file = filesystem_.open(path.c_str(), FILE_READ);
  if (!file || file.isDirectory()) {
    return false;
  }

  content.resize(file.size());
  const size_t count = content.empty()
                           ? 0
                           : file.read(reinterpret_cast<uint8_t*>(&content[0]), content.size());
  file.close();
  return count == content.size();
}

bool LittleFsFileStore::remove(const std::string& path) {
  if (!ready_) {
    return false;
  }

  return filesystem_.remove(path.c_str());
}

std::vector<std::string> LittleFsFileStore::list(const std::string& prefix) const {
  std::vector<std::string> paths;
  if (!ready_) {
    return paths;
  }

  std::string base = prefix;
  while (base.size() > 1U && base.back() == '/') {
    base.pop_back();
  }

  File directory = filesystem_.open(base.c_str(), FILE_READ);
  if (!directory || !directory.isDirectory()) {
    return paths;
  }

  File entry = directory.openNextFile();
  while (entry) {
    if (!entry.isDirectory()) {
      // Arduino-ESP32 2.x returns the bare file name here (1.x returned the full path);
      // callers need a path they can open, so always return "<dir>/<name>".
      std::string name = entry.name();
      const std::string::size_type slash = name.find_last_of('/');
      if (slash != std::string::npos) {
        name = name.substr(slash + 1U);
      }
      if (!name.empty()) {
        paths.push_back(base == "/" ? "/" + name : base + "/" + name);
      }
    }
    entry = directory.openNextFile();
  }

  return paths;
}

bool LittleFsFileStore::ensureParentDirectory(const std::string& path) {
  if (!ready_) {
    return false;
  }

  const std::string parentDirectory = parentDirectoryForPath(path);
  if (parentDirectory == "/") {
    return true;
  }

  if (filesystem_.exists(parentDirectory.c_str())) {
    return true;
  }

  return filesystem_.mkdir(parentDirectory.c_str());
}

}  // namespace lamp::storage