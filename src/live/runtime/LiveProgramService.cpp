#include "live/runtime/LiveProgramService.h"

#include "effects/ClockOverlay.h"
#include "live/dsl/Parser.h"

namespace lamp::live::runtime {

bool LiveProgramService::validateSource(const std::string& source,
                                        std::vector<lamp::live::Diagnostic>& diagnostics) const {
  diagnostics.clear();

  CompiledProgram program;
  return compileSource(source, program, diagnostics);
}

bool LiveProgramService::runTemporary(const std::string& source,
                                      std::vector<lamp::live::Diagnostic>& diagnostics) {
  diagnostics.clear();

  CompiledProgram program;
  if (!compileSource(source, program, diagnostics)) {
    return false;
  }

  activeProgram_ = std::move(program);
  state_.active = true;
  state_.temporary = true;
  state_.autoplayActive = false;
  state_.activePresetId.clear();
  restartEffectClock();
  return true;
}

bool LiveProgramService::activatePreset(const lamp::live::PresetModel& preset,
                                        std::vector<lamp::live::Diagnostic>& diagnostics) {
  diagnostics.clear();

  CompiledProgram program;
  if (!compileSource(preset.source, program, diagnostics)) {
    return false;
  }

  activeProgram_ = std::move(program);
  state_.active = true;
  state_.temporary = false;
  state_.activePresetId = preset.id;
  restartEffectClock();
  return true;
}

void LiveProgramService::stop() {
  activeProgram_ = CompiledProgram{};
  state_ = LiveProgramState{};
  restartEffectClock();
}

void LiveProgramService::setAutoplayActive(bool active) {
  state_.autoplayActive = active;
}

LiveProgramState LiveProgramService::state() const {
  return state_;
}

bool LiveProgramService::isDark() const {
  return state_.active && activeProgram_.layers.empty() && !activeProgram_.clockConfig.enabled;
}

void LiveProgramService::restartEffectClock() {
  clockPending_ = true;
}

bool LiveProgramService::render(const RuntimeContext& runtimeContext,
                                lamp::FrameBuffer& frameBuffer,
                                const void* clockOverlay,
                                const std::string& currentTime) const {
  if (!state_.active) {
    return false;
  }

  if (clockPending_) {
    effectStartMs_ = runtimeContext.nowMs;
    clockPending_ = false;
  }

  ExecutionContext context;
  context.timeSeconds = static_cast<float>(runtimeContext.nowMs - effectStartMs_) / 1000.0f;
  context.deltaSeconds = static_cast<float>(runtimeContext.deltaMs) / 1000.0f;
  context.temperatureC = runtimeContext.temperatureC;
  context.humidityPercent = runtimeContext.humidityPercent;
  context.clockOverlay = static_cast<const lamp::effects::ClockOverlay*>(clockOverlay);
  context.currentTime = currentTime;
  context.nowMs = runtimeContext.nowMs;
  context.sensorAvailable = runtimeContext.sensorAvailable;
  executor_.render(activeProgram_, context, frameBuffer);
  return true;
}

bool LiveProgramService::compileSource(const std::string& source, CompiledProgram& program,
                                       std::vector<lamp::live::Diagnostic>& diagnostics) const {
  lamp::live::dsl::Program parsedProgram;
  if (!lamp::live::dsl::parseProgram(source, parsedProgram, diagnostics)) {
    return false;
  }

  return compiler_.compile(parsedProgram, program, diagnostics);
}

}  // namespace lamp::live::runtime
