#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <stddef.h>

#include "time/ITimeSource.h"

namespace lamp::time {

// Web servers tell the time with every answer, in the Date header. Unlike NTP this gets through
// wherever a browser does: many home networks and providers let no NTP out.
//
// Looking up a name alone may take 15 s when the internet is gone, so the question is asked from
// a task of its own, which lives only until the answer.
class HttpTimeSource : public ITimeSource {
 public:
  void ask() override;
  bool takeAnswer(int64_t& epoch) override;

 private:
  struct Answer {
    int64_t epoch;
    uint32_t receivedMs;
  };

  static void runQuestion(void* source);
  Answer askServers();

  QueueHandle_t answers_ = nullptr;
  bool notAsked_ = false;    // there was no memory for the question
  size_t firstServer_ = 0;  // the one that answered last time
};

}  // namespace lamp::time
