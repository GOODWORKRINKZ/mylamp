#pragma once

#include <stddef.h>

namespace lamp::update {

// A body read front to back: a TLS connection on the lamp, a string in the tests. The two
// methods are exactly what ArduinoJson asks of a custom reader, so a release list is parsed
// straight from the network instead of being held in memory first.
class IByteReader {
 public:
  virtual ~IByteReader() = default;

  // The next byte, or -1 when the body is over or the connection has failed.
  virtual int read() = 0;

  // Fills as much of `buffer` as the body still has; fewer than `length` bytes means the end.
  virtual size_t readBytes(char* buffer, size_t length) = 0;
};

}  // namespace lamp::update
