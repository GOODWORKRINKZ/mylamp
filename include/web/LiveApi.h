#pragma once

#include <string>

#include "live/PictureMemory.h"
#include "live/runtime/LiveProgramService.h"

namespace lamp::web {

struct LiveApiResponse {
  int statusCode = 500;
  std::string body;
};

// Both take the body over and drop it once the program is taken out: a program and its request
// are several KB each, and compiling needs the room.
LiveApiResponse handleLiveValidateRequest(lamp::live::runtime::LiveProgramService& runtimeService,
                                          std::string body);
LiveApiResponse handleLiveRunRequest(lamp::live::runtime::LiveProgramService& runtimeService,
                                     lamp::live::PictureMemory& pictureMemory, std::string body);

}  // namespace lamp::web