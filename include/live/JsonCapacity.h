#pragma once

#include <ArduinoJson.h>

#include <string>

namespace lamp::live {

// Room for parsing `json`: every value of it and a copy of every string. A document that runs
// out of room refuses the text, and one that is being built silently drops the rest.
inline size_t capacityToParse(const std::string& json) {
  size_t values = 1;
  for (const char letter : json) {
    if (letter == ',' || letter == '{' || letter == '[') {
      ++values;
    }
  }
  return values * JSON_OBJECT_SIZE(1) + json.size();
}

}  // namespace lamp::live
