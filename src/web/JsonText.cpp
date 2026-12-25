#include "web/JsonText.h"

#include <cmath>

namespace lamp::web {

std::string escapeJson(const std::string& input) {
  static constexpr char kHex[] = "0123456789abcdef";

  std::string output;
  output.reserve(input.size());

  for (const char ch : input) {
    switch (ch) {
      case '\\':
        output += "\\\\";
        break;
      case '"':
        output += "\\\"";
        break;
      case '\n':
        output += "\\n";
        break;
      case '\r':
        output += "\\r";
        break;
      case '\t':
        output += "\\t";
        break;
      default: {
        const unsigned char code = static_cast<unsigned char>(ch);
        if (code < 0x20U) {
          output += "\\u00";
          output += kHex[code >> 4U];
          output += kHex[code & 0x0FU];
        } else {
          output += ch;
        }
        break;
      }
    }
  }

  return output;
}

std::string formatDecimal(float value) {
  if (!std::isfinite(value)) {
    return "null";
  }

  // Integer arithmetic on purpose: std::ostringstream drags ~180 KB of locale code into the
  // image, and the app partition is only 1.5 MB.
  const long hundredths = std::lround(value * 100.0f);
  const unsigned long magnitude =
      hundredths < 0 ? 0UL - static_cast<unsigned long>(hundredths)
                     : static_cast<unsigned long>(hundredths);
  const unsigned long whole = magnitude / 100UL;
  const unsigned long fraction = magnitude % 100UL;

  // -0.001 rounds to zero hundredths, so "-0" never appears.
  std::string formatted = hundredths < 0 ? "-" : "";
  formatted += std::to_string(whole);
  if (fraction == 0UL) {
    return formatted;
  }

  formatted += '.';
  formatted += static_cast<char>('0' + fraction / 10UL);
  if (fraction % 10UL != 0UL) {
    formatted += static_cast<char>('0' + fraction % 10UL);
  }
  return formatted;
}

}  // namespace lamp::web
