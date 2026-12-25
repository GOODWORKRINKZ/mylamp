#include "time/HttpTimeSource.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClient.h>
#include <freertos/task.h>

#include "time/HttpDate.h"
#include "time/LampClock.h"

namespace lamp::time {

namespace {

// Plain HTTP: the lamp has no secret to tell, and a certificate cannot be checked without the
// time anyway. Not every server will do: some send no Date, others one that is a day old.
constexpr const char* kServers[] = {
    "http://connectivitycheck.gstatic.com/generate_204",
    "http://yandex.ru/",
    "http://mail.ru/",
};
constexpr size_t kServerCount = sizeof(kServers) / sizeof(kServers[0]);
constexpr uint16_t kServerTimeoutMs = 3000;
constexpr uint32_t kTaskStackBytes = 8 * 1024;
constexpr UBaseType_t kTaskPriority = 1;  // the same as the picture: they take turns

int64_t askServer(const char* url) {
  WiFiClient connection;
  HTTPClient http;
  http.setReuse(false);
  http.setConnectTimeout(kServerTimeoutMs);
  http.setTimeout(kServerTimeoutMs);
  if (!http.begin(connection, url)) {
    return 0;
  }
  const char* wanted[] = {"Date"};
  http.collectHeaders(wanted, 1);
  // Any answer will do, a redirect or an error included: the time is in all of them.
  const int code = http.sendRequest("HEAD");
  const int64_t epoch = code > 0 ? parseHttpDate(http.header("Date").c_str()) : 0;
  http.end();
  return epoch;
}

}  // namespace

void HttpTimeSource::ask() {
  if (answers_ == nullptr) {
    answers_ = xQueueCreate(1, sizeof(Answer));
  }
  notAsked_ = answers_ == nullptr || xTaskCreate(runQuestion, "clock", kTaskStackBytes, this,
                                                 kTaskPriority, nullptr) != pdPASS;
}

bool HttpTimeSource::takeAnswer(int64_t& epoch) {
  epoch = 0;
  if (notAsked_) {
    notAsked_ = false;
    return true;
  }
  Answer answer;
  if (answers_ == nullptr || xQueueReceive(answers_, &answer, 0) != pdTRUE) {
    return false;
  }
  if (answer.epoch > 0) {
    // The answer may have waited for a slow frame or for an update to finish.
    epoch = answer.epoch + (millis() - answer.receivedMs) / 1000UL;
  }
  return true;
}

void HttpTimeSource::runQuestion(void* source) {
  HttpTimeSource* self = static_cast<HttpTimeSource*>(source);
  const Answer answer = self->askServers();
  xQueueOverwrite(self->answers_, &answer);
  vTaskDelete(nullptr);  // Does not return: nothing with a destructor may be left here.
}

HttpTimeSource::Answer HttpTimeSource::askServers() {
  for (size_t attempt = 0; attempt < kServerCount; ++attempt) {
    const size_t server = (firstServer_ + attempt) % kServerCount;
    const int64_t epoch = askServer(kServers[server]);
    if (epoch >= LampClock::kEarliestTime) {
      firstServer_ = server;
      return Answer{epoch, millis()};
    }
  }
  return Answer{0, millis()};
}

}  // namespace lamp::time
