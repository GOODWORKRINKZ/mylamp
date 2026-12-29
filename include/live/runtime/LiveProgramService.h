#pragma once

#include <stdint.h>

#include <string>
#include <vector>

#include "FrameBuffer.h"
#include "live/Diagnostic.h"
#include "live/PresetModel.h"
#include "live/runtime/CompiledProgram.h"
#include "live/runtime/Compiler.h"
#include "live/runtime/Executor.h"
#include "live/runtime/RuntimeContext.h"

namespace lamp::live::runtime {

struct LiveProgramState {
  bool active = false;
  bool temporary = false;
  bool autoplayActive = false;
  std::string activePresetId;
};

class LiveProgramService {
 public:
  bool validateSource(const std::string& source, std::vector<lamp::live::Diagnostic>& diagnostics);
  // `continues`: this is the running picture with a stroke more. It goes on from the same moment
  // and appears at once, where another picture starts from its beginning and melts in.
  bool runTemporary(const std::string& source, std::vector<lamp::live::Diagnostic>& diagnostics,
                    bool continues = false);
  bool activatePreset(const lamp::live::PresetModel& preset,
                      std::vector<lamp::live::Diagnostic>& diagnostics);
  void stop();
  void setAutoplayActive(bool active);
  LiveProgramState state() const;
  // Changes with every program that is started or stopped.
  uint32_t revision() const;
  // The last change was a stroke in the same picture.
  bool continues() const;
  // The running program draws nothing at all: that is how the lamp was switched off before it
  // had a switch.
  bool isDark() const;
  bool render(const RuntimeContext& runtimeContext, lamp::FrameBuffer& frameBuffer,
              const void* clockOverlay = nullptr,
              const std::string& currentTime = "") const;
  // Something else is on the screen. The program goes on when its turn comes; until then it holds
  // no memory besides its own.
  void rest();

 private:
  bool compileSource(const std::string& source, CompiledProgram& program,
                     std::vector<lamp::live::Diagnostic>& diagnostics);
  void restart(bool continues = false);

  Compiler compiler_;
  Executor executor_;
  CompiledProgram activeProgram_;
  LiveProgramState state_;
  uint32_t revision_ = 0;
  bool continues_ = false;
  // `t` in the DSL counts from the moment the effect was (re)started, so every effect
  // can have an intro and float precision does not degrade with device uptime.
  mutable bool clockPending_ = true;
  mutable uint32_t effectStartMs_ = 0;
};

}  // namespace lamp::live::runtime
