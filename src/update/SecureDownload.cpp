#include "update/SecureDownload.h"

#include <Arduino.h>

#include <algorithm>

#include "network/InternetLink.h"

namespace lamp::update {

extern const uint8_t rootca_crt_bundle_start[] asm("_binary_x509_crt_bundle_start");

namespace {

constexpr int32_t kConnectTimeoutMs = 5000;
constexpr unsigned long kHandshakeTimeoutSeconds = 15;
constexpr uint16_t kResponseTimeoutMs = 10000;
constexpr unsigned long kStallTimeoutMs = 15000;

std::string describeRefusal(int code) {
  if (code > 0) {
    return "http-" + std::to_string(code);
  }
  return code == HTTPC_ERROR_READ_TIMEOUT ? "http-timeout" : "connection-failed";
}

}  // namespace

bool SecureDownload::open(const std::string& url, const char* accept, std::string& error) {
  error.clear();
  error_.clear();
  status_ = 0;
  contentLength_ = 0;
  received_ = 0;
  buffered_ = 0;
  taken_ = 0;

  if (!network::hasInternetLink()) {
    error = "wifi-disconnected";
    return false;
  }

  client_.setCACertBundle(rootca_crt_bundle_start);
  client_.setHandshakeTimeout(kHandshakeTimeoutSeconds);
  http_.setConnectTimeout(kConnectTimeoutMs);
  http_.setTimeout(kResponseTimeoutMs);
  http_.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  // HTTP/1.0 keeps the body free of chunk headers and closes the connection after every answer:
  // a kept-alive one would be reused for the host the redirect points to.
  http_.useHTTP10(true);
  http_.setUserAgent("mylamp-firmware-updater");
  if (!http_.begin(client_, url.c_str())) {
    error = "http-begin-failed";
    return false;
  }
  http_.addHeader("Accept", accept);

  const int code = http_.GET();
  status_ = code > 0 ? code : 0;
  if (code != HTTP_CODE_OK) {
    error = describeRefusal(code);
    char reason[96] = "";
    client_.lastError(reason, sizeof(reason));
    Serial.printf("download: %s %s %s\n", error.c_str(), url.c_str(), reason);
    return false;
  }

  const int announced = http_.getSize();
  contentLength_ = announced > 0 ? static_cast<size_t>(announced) : 0;
  return true;
}

int SecureDownload::readSome(uint8_t* buffer, size_t capacity) {
  if (!error_.empty()) {
    return -1;
  }

  const bool lengthKnown = contentLength_ > 0;
  if (lengthKnown) {
    if (received_ >= contentLength_) {
      return 0;
    }
    capacity = std::min(capacity, contentLength_ - received_);
  }

  const unsigned long startedMs = millis();
  while (true) {
    const int available = client_.available();
    if (available > 0) {
      const int count =
          client_.read(buffer, std::min(capacity, static_cast<size_t>(available)));
      if (count > 0) {
        received_ += static_cast<size_t>(count);
        return count;
      }
    }

    if (!client_.connected()) {
      if (!lengthKnown) {
        return 0;  // HTTP/1.0: a body of unknown length ends with the connection.
      }
      error_ = "connection-lost";
      return -1;
    }

    if (millis() - startedMs > kStallTimeoutMs) {
      error_ = "download-stalled";
      return -1;
    }
    delay(1);
  }
}

int SecureDownload::read() {
  if (taken_ == buffered_) {
    const int count = readSome(buffer_, sizeof(buffer_));
    if (count <= 0) {
      return -1;
    }
    buffered_ = static_cast<size_t>(count);
    taken_ = 0;
  }
  return buffer_[taken_++];
}

size_t SecureDownload::readBytes(char* buffer, size_t length) {
  size_t count = 0;
  while (count < length) {
    const int next = read();
    if (next < 0) {
      break;
    }
    buffer[count++] = static_cast<char>(next);
  }
  return count;
}

}  // namespace lamp::update
