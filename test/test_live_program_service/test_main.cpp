#include <unity.h>

#include <cstdlib>
#include <new>
#include <string>
#include <vector>

#include "FrameBuffer.h"
#include "MatrixLayout.h"
#include "effects/ClockOverlay.h"
#include "live/Diagnostic.h"
#include "live/PresetModel.h"
#include "live/runtime/LiveProgramService.h"
#include "live/runtime/RuntimeContext.h"

// The heap of the lamp: `g_refusals` more requests find no room, and then there is some again.
static int g_refusals = 0;

void* operator new(size_t size) {
  while (true) {
    void* memory = g_refusals == 0 ? std::malloc(size == 0 ? 1 : size) : nullptr;
    if (memory != nullptr) return memory;
    if (g_refusals > 0) --g_refusals;
    const std::new_handler handler = std::get_new_handler();
    if (handler == nullptr) std::abort();
    handler();
  }
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

namespace {

const char* kSimpleSource =
    "effect \"dot\"\n"
    "sprite dot {\n"
    "  bitmap \"\"\"\n"
    "  #\n"
    "  \"\"\"\n"
    "}\n"
    "layer dot1 {\n"
    "  use dot\n"
    "  color rgb(200, 40, 10)\n"
    "  x = 1\n"
    "  y = 2\n"
    "  scale = 1\n"
    "  visible = 1\n"
    "}\n";

lamp::Rgb renderPixel(lamp::live::runtime::LiveProgramService& service, uint16_t x, uint16_t y) {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::RuntimeContext runtimeContext;
  runtimeContext.nowMs = 1000U;
  runtimeContext.deltaMs = 16U;
  runtimeContext.temperatureC = 22.0f;
  runtimeContext.humidityPercent = 50.0f;
  TEST_ASSERT_TRUE(service.render(runtimeContext, frameBuffer));
  // FrameBuffer rows follow DSL y (height), columns follow DSL x (around the cylinder).
  return frameBuffer.getPixel(static_cast<int16_t>(y), static_cast<int16_t>(x));
}

uint16_t litInRows(const lamp::FrameBuffer& frameBuffer, int16_t first, int16_t last) {
  uint16_t lit = 0;
  for (int16_t row = first; row <= last; ++row) {
    for (int16_t column = 0; column < 32; ++column) {
      const lamp::Rgb pixel = frameBuffer.getPixel(row, column);
      if (pixel.r != 0 || pixel.g != 0 || pixel.b != 0) {
        ++lit;
      }
    }
  }
  return lit;
}

void test_temporary_run_activates_program_and_renders() {
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;

  TEST_ASSERT_TRUE(service.runTemporary(kSimpleSource, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(diagnostics.size()));

  const lamp::live::runtime::LiveProgramState state = service.state();
  TEST_ASSERT_TRUE(state.active);
  TEST_ASSERT_TRUE(state.temporary);
  TEST_ASSERT_FALSE(state.autoplayActive);
  TEST_ASSERT_EQUAL_STRING("", state.activePresetId.c_str());

  const lamp::Rgb pixel = renderPixel(service, 1U, 2U);
  TEST_ASSERT_EQUAL_UINT8(200U, pixel.r);
  TEST_ASSERT_EQUAL_UINT8(40U, pixel.g);
  TEST_ASSERT_EQUAL_UINT8(10U, pixel.b);
}

void test_activate_preset_sets_active_preset_state() {
  lamp::live::runtime::LiveProgramService service;
  lamp::live::PresetModel preset;
  preset.id = "warm-dot";
  preset.name = "Warm Dot";
  preset.source = kSimpleSource;

  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.activatePreset(preset, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(diagnostics.size()));

  const lamp::live::runtime::LiveProgramState state = service.state();
  TEST_ASSERT_TRUE(state.active);
  TEST_ASSERT_FALSE(state.temporary);
  TEST_ASSERT_EQUAL_STRING("warm-dot", state.activePresetId.c_str());
}

void test_stop_program_clears_active_state_and_rendering() {
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(kSimpleSource, diagnostics));

  service.stop();

  const lamp::live::runtime::LiveProgramState state = service.state();
  TEST_ASSERT_FALSE(state.active);
  TEST_ASSERT_FALSE(state.temporary);
  TEST_ASSERT_FALSE(state.autoplayActive);
  TEST_ASSERT_EQUAL_STRING("", state.activePresetId.c_str());

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::RuntimeContext runtimeContext;
  TEST_ASSERT_FALSE(service.render(runtimeContext, frameBuffer));
}

void test_manual_run_stops_autoplay_immediately() {
  lamp::live::runtime::LiveProgramService service;
  service.setAutoplayActive(true);

  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(kSimpleSource, diagnostics));

  const lamp::live::runtime::LiveProgramState state = service.state();
  TEST_ASSERT_TRUE(state.active);
  TEST_ASSERT_FALSE(state.autoplayActive);
  TEST_ASSERT_TRUE(state.temporary);
}

void test_every_new_picture_is_noticed_and_a_faulty_one_is_not() {
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  const uint32_t atStart = service.revision();

  TEST_ASSERT_TRUE(service.runTemporary(kSimpleSource, diagnostics));
  const uint32_t first = service.revision();
  TEST_ASSERT_TRUE(first != atStart);
  TEST_ASSERT_TRUE(service.runTemporary(kSimpleSource, diagnostics));
  const uint32_t again = service.revision();
  TEST_ASSERT_TRUE(again != first);

  TEST_ASSERT_FALSE(service.runTemporary("not a program", diagnostics));
  TEST_ASSERT_EQUAL_UINT32(again, service.revision());
  service.stop();
  TEST_ASSERT_TRUE(service.revision() != again);
}

// Where the dot of a picture that moves a cell a second is at this moment.
int dotAt(lamp::live::runtime::LiveProgramService& service, uint32_t nowMs) {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::RuntimeContext runtimeContext;
  runtimeContext.nowMs = nowMs;
  TEST_ASSERT_TRUE(service.render(runtimeContext, frameBuffer));
  for (int16_t x = 0; x < 32; ++x) {
    if (frameBuffer.getPixel(0, x).r != 0) return x;
  }
  return -1;
}

void test_a_stroke_more_does_not_start_the_picture_anew() {
  const std::string moving =
      "effect \"walk\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer dot1 {\n"
      "  use dot\n"
      "  x = t\n"
      "}\n";
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;

  TEST_ASSERT_TRUE(service.runTemporary(moving, diagnostics, true));
  TEST_ASSERT_FALSE(service.continues());  // there was nothing before it
  TEST_ASSERT_EQUAL_INT(0, dotAt(service, 1000U));
  TEST_ASSERT_EQUAL_INT(5, dotAt(service, 6000U));

  const uint32_t before = service.revision();
  TEST_ASSERT_TRUE(service.runTemporary(moving, diagnostics, true));
  TEST_ASSERT_TRUE(service.continues());
  TEST_ASSERT_TRUE(service.revision() != before);
  TEST_ASSERT_EQUAL_INT(6, dotAt(service, 7000U));

  TEST_ASSERT_TRUE(service.runTemporary(moving, diagnostics));
  TEST_ASSERT_FALSE(service.continues());
  TEST_ASSERT_EQUAL_INT(0, dotAt(service, 8000U));
}

void test_clock_waits_for_the_time_and_its_second_line_for_a_sensor() {
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(kSimpleSource, diagnostics));

  const lamp::effects::ClockOverlay overlay;
  lamp::MatrixLayout layout;
  lamp::live::runtime::RuntimeContext runtimeContext;
  runtimeContext.temperatureC = 22.0f;
  runtimeContext.humidityPercent = 50.0f;

  lamp::FrameBuffer unknownTime(layout);
  TEST_ASSERT_TRUE(service.render(runtimeContext, unknownTime, &overlay, ""));
  TEST_ASSERT_EQUAL_UINT16(1U, litInRows(unknownTime, 0, 15));  // the dot of the picture

  // Digits take rows 1..5, the temperature and the humidity rows 8..12.
  lamp::FrameBuffer withoutSensor(layout);
  TEST_ASSERT_TRUE(service.render(runtimeContext, withoutSensor, &overlay, "12:34:56"));
  TEST_ASSERT_GREATER_THAN_UINT16(20U, litInRows(withoutSensor, 1, 5));
  TEST_ASSERT_EQUAL_UINT16(0U, litInRows(withoutSensor, 6, 15));

  runtimeContext.sensorAvailable = true;
  lamp::FrameBuffer withSensor(layout);
  TEST_ASSERT_TRUE(service.render(runtimeContext, withSensor, &overlay, "12:34:56"));
  TEST_ASSERT_GREATER_THAN_UINT16(20U, litInRows(withSensor, 8, 12));
}

void test_picture_on_the_lamp_gives_its_memory_to_the_new_one() {
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(kSimpleSource, diagnostics));
  const uint32_t shown = service.revision();
  const std::string good = kSimpleSource;
  const std::string faulty = "effect \"x\"\nlayer l {\n  use nothing\n}\n";

  g_refusals = 1;
  TEST_ASSERT_TRUE(service.runTemporary(good, diagnostics));
  TEST_ASSERT_TRUE(service.state().active);
  TEST_ASSERT_NOT_EQUAL(shown, service.revision());
  TEST_ASSERT_EQUAL_UINT8(200U, renderPixel(service, 1U, 2U).r);

  // The new one is faulty, and the old one is gone already: the lamp is without a picture.
  g_refusals = 1;
  TEST_ASSERT_FALSE(service.runTemporary(faulty, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(diagnostics.size()));
  TEST_ASSERT_FALSE(service.state().active);
  TEST_ASSERT_EQUAL_INT(0, g_refusals);
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_temporary_run_activates_program_and_renders);
  RUN_TEST(test_activate_preset_sets_active_preset_state);
  RUN_TEST(test_stop_program_clears_active_state_and_rendering);
  RUN_TEST(test_manual_run_stops_autoplay_immediately);
  RUN_TEST(test_every_new_picture_is_noticed_and_a_faulty_one_is_not);
  RUN_TEST(test_a_stroke_more_does_not_start_the_picture_anew);
  RUN_TEST(test_clock_waits_for_the_time_and_its_second_line_for_a_sensor);
  RUN_TEST(test_picture_on_the_lamp_gives_its_memory_to_the_new_one);
  return UNITY_END();
}