#include "live/runtime/LiveProgramService.h"

#include <cstdlib>
#include <new>

#include "effects/ClockOverlay.h"
#include "live/dsl/Parser.h"

namespace lamp::live::runtime {

namespace {

// Compiling is the hungriest thing the lamp does, and in a firmware without exceptions an
// allocation that fails is std::abort() and a restart. Before that the picture on the lamp
// gives its memory to the one being compiled.
CompiledProgram* g_onTheLamp = nullptr;

void giveUpThePicture() {
  if (g_onTheLamp == nullptr) std::abort();
  *g_onTheLamp = CompiledProgram{};
  g_onTheLamp = nullptr;
}

}  // namespace

bool LiveProgramService::validateSource(const std::string& source,
                                        std::vector<lamp::live::Diagnostic>& diagnostics) {
  diagnostics.clear();

  CompiledProgram program;
  return compileSource(source, program, diagnostics);
}

bool LiveProgramService::runTemporary(const std::string& source,
                                      std::vector<lamp::live::Diagnostic>& diagnostics, bool continues) {
  diagnostics.clear();

  CompiledProgram program;
  if (!compileSource(source, program, diagnostics)) {
    return false;
  }

  const bool hasBefore = state_.active;
  activeProgram_ = std::move(program);
  state_.active = true;
  state_.temporary = true;
  state_.autoplayActive = false;
  state_.activePresetId.clear();
  restart(continues && hasBefore);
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
  restart();
  return true;
}

void LiveProgramService::stop() {
  activeProgram_ = CompiledProgram{};
  state_ = LiveProgramState{};
  restart();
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

uint32_t LiveProgramService::revision() const {
  return revision_;
}

bool LiveProgramService::continues() const {
  return continues_;
}

void LiveProgramService::restart(bool continues) {
  ++revision_;
  continues_ = continues;
  if (!continues) {
    clockPending_ = true;
  }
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

void LiveProgramService::rest() {
  executor_.releaseScratch();
}

bool LiveProgramService::compileSource(const std::string& source, CompiledProgram& program,
                                       std::vector<lamp::live::Diagnostic>& diagnostics) {
  g_onTheLamp = &activeProgram_;
  const std::new_handler before = std::set_new_handler(giveUpThePicture);
  lamp::live::dsl::Program parsedProgram;
  const bool compiled = lamp::live::dsl::parseProgram(source, parsedProgram, diagnostics) &&
                        compiler_.compile(parsedProgram, program, diagnostics);
  std::set_new_handler(before);
  if (g_onTheLamp == nullptr) stop();  // there is no picture on the lamp any more
  g_onTheLamp = nullptr;
  return compiled;
}

}  // namespace lamp::live::runtime
