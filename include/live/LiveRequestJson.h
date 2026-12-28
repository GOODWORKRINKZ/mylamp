#pragma once

#include <string>
#include <vector>

#include "live/Diagnostic.h"

namespace lamp::live {

struct LiveRequest {
  std::string source;
  std::string presetName;
};

// Reads the text in its own memory: hand it over with std::move() and there is no second copy.
bool parseLiveRequestJson(std::string json, LiveRequest& request);
std::string buildDiagnosticResponseJson(bool ok, const std::vector<Diagnostic>& diagnostics);

}  // namespace lamp::live
