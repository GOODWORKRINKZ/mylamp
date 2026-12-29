#include "network/StreamSocket.h"

#include <lwip/sockets.h>
#include <string.h>

#include "live/PixelStream.h"

namespace lamp::network {

// The sockets of lwIP and not WiFiUDP: that one takes two blocks of the heap for every packet,
// and there are fifty of them a second.
bool StreamSocket::open() {
  if (socket_ >= 0) return true;
  socket_ = lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (socket_ < 0) return false;
  sockaddr_in address;
  memset(&address, 0, sizeof(address));
  address.sin_family = AF_INET;
  address.sin_port = htons(lamp::live::PixelStream::kPort);
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  if (lwip_bind(socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0) return true;
  lwip_close(socket_);
  socket_ = -1;
  return false;
}

size_t StreamSocket::receive(uint8_t* buffer, size_t size, uint32_t patienceMs) {
  if (!open()) return 0;
  int received = static_cast<int>(lwip_recv(socket_, buffer, size, MSG_DONTWAIT));
  if (received <= 0 && patienceMs > 0) {
    fd_set door;
    FD_ZERO(&door);
    FD_SET(socket_, &door);
    timeval patience;
    patience.tv_sec = patienceMs / 1000;
    patience.tv_usec = patienceMs % 1000 * 1000;
    if (lwip_select(socket_ + 1, &door, nullptr, nullptr, &patience) > 0) {
      received = static_cast<int>(lwip_recv(socket_, buffer, size, MSG_DONTWAIT));
    }
  }
  return received > 0 ? static_cast<size_t>(received) : 0;
}

}  // namespace lamp::network
