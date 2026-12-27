#include "network/StreamSocket.h"

#include <lwip/sockets.h>
#include <string.h>

#include "live/PixelStream.h"

namespace lamp::network {

// The sockets of lwIP and not WiFiUDP: that one takes two blocks of the heap for every packet,
// and there are fifty of them a second.
size_t StreamSocket::receive(uint8_t* buffer, size_t size) {
  if (socket_ < 0) {
    socket_ = lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_ < 0) return 0;
    sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(lamp::live::PixelStream::kPort);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    if (lwip_bind(socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
      lwip_close(socket_);
      socket_ = -1;
      return 0;
    }
  }
  const int received = static_cast<int>(lwip_recv(socket_, buffer, size, MSG_DONTWAIT));
  return received > 0 ? static_cast<size_t>(received) : 0;
}

}  // namespace lamp::network
