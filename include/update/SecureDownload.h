#pragma once

#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include <string>

#include "update/IByteReader.h"

namespace lamp::update {

// One HTTPS GET whose body is read front to back and never held in memory as a whole.
//
// The server is checked against the certificate bundle built into the core, redirects are
// followed (GitHub hands release files over from another host), and a connection that has gone
// quiet is reported instead of being waited for forever.
//
// About 1 KB plus the TLS buffers: create it on the heap, the loop task has a small stack.
class SecureDownload final : public IByteReader {
 public:
  SecureDownload() = default;
  SecureDownload(const SecureDownload&) = delete;
  SecureDownload& operator=(const SecureDownload&) = delete;

  // True only for a "200 OK" answer. Otherwise `error` holds a code for the web interface and
  // status() tells what the server said, 0 when it said nothing.
  bool open(const std::string& url, const char* accept, std::string& error);

  int status() const { return status_; }

  // Size of the body as announced by the server, 0 when it was not announced.
  size_t contentLength() const { return contentLength_; }

  // The next bytes of the body: how many were read, 0 at its end, -1 on failure - see error().
  int readSome(uint8_t* buffer, size_t capacity);

  const std::string& error() const { return error_; }

  int read() override;
  size_t readBytes(char* buffer, size_t length) override;

 private:
  // The order matters: HTTPClient closes the connection from its destructor.
  WiFiClientSecure client_;
  HTTPClient http_;
  int status_ = 0;
  size_t contentLength_ = 0;
  size_t received_ = 0;
  std::string error_;
  uint8_t buffer_[512];
  size_t buffered_ = 0;
  size_t taken_ = 0;
};

}  // namespace lamp::update
