#pragma once

#include <stddef.h>
#include <stdint.h>

namespace lamp::network {

// The door through which live::PixelStream gets its packets.
class StreamSocket {
 public:
  // Puts the next packet into `buffer` and says how long it is; 0 when there is none. Opens the
  // port on the first call, so there has to be a network by then.
  size_t receive(uint8_t* buffer, size_t size);

 private:
  int socket_ = -1;
};

}  // namespace lamp::network
