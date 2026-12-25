#pragma once

#include <string>

namespace lamp::web {

// Text for the inside of a JSON string literal: quotes, backslashes and control characters escaped.
std::string escapeJson(const std::string& input);

// "23.5", "48.25", "7": at most two decimals, no trailing zeros. A value JSON cannot carry
// (NaN, infinity) becomes "null".
std::string formatDecimal(float value);

}  // namespace lamp::web
