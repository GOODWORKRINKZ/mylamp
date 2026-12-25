#pragma once

#include <stdint.h>

namespace lamp::time {

// Seconds since 1970 for the Date header of a web server, "Tue, 02 Jun 2026 09:32:41 GMT".
// Returns 0 for anything else.
int64_t parseHttpDate(const char* text);

}  // namespace lamp::time
