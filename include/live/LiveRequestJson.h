#pragma once

#include <string>
#include <vector>

#include "live/Diagnostic.h"

namespace lamp::live {

struct LiveRequest {
  std::string source;
  std::string presetName;
  // The picture on the lamp with something changed in it, not another one.
  bool continues = false;
};

// Reads the text in its own memory: hand it over with std::move() and there is no second copy.
bool parseLiveRequestJson(std::string json, LiveRequest& request);
std::string buildDiagnosticResponseJson(bool ok, const std::vector<Diagnostic>& diagnostics);

}  // namespace lamp::live
