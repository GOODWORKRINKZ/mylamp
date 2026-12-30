#include <unity.h>

#include "FrameBuffer.h"
#include "AppConfig.h"
#include "effects/ClockOverlay.h"
#include "effects/EffectContext.h"
#include "effects/SolidColorEffect.h"

namespace {

void test_solid_color_effect_fills_entire_buffer() {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);
  lamp::effects::SolidColorEffect effect(lamp::Rgb{8, 16, 32});
  lamp::effects::EffectContext context{1234, buffer};

  effect.render(context);

  for (uint16_t index = 0; index < buffer.size(); ++index) {
    const lamp::Rgb pixel = buffer.pixelAtIndex(index);
    TEST_ASSERT_EQUAL_UINT8(8, pixel.r);
    TEST_ASSERT_EQUAL_UINT8(16, pixel.g);
    TEST_ASSERT_EQUAL_UINT8(32, pixel.b);
  }
}

void test_clock_overlay_renders_binary_columns_for_current_time() {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);
  lamp::effects::ClockOverlay overlay;

  overlay.render("12:34:56", buffer, 0U, 0.0f, 0.0f, false);

  uint16_t litPixels = 0;
  uint16_t separatorPixels = 0;
  for (uint16_t index = 0; index < buffer.size(); ++index) {
    const lamp::Rgb pixel = buffer.pixelAtIndex(index);
    if (pixel.r != 0 || pixel.g != 0 || pixel.b != 0) {
      ++litPixels;
    }

    // kSeparatorColor in ClockOverlay.cpp
    if (pixel.r == 180 && pixel.g == 220 && pixel.b == 255) {
      ++separatorPixels;
    }
  }

  TEST_ASSERT_GREATER_THAN_UINT16(4U, litPixels);
  TEST_ASSERT_GREATER_THAN_UINT16(0U, separatorPixels);
}

bool look_the_same(float temperature, float humidity, float other_temperature, float other_humidity) {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer one(layout);
  lamp::FrameBuffer other(layout);
  lamp::effects::ClockOverlay overlay;
  overlay.render("12:34:56", one, 0U, temperature, humidity, true);
  overlay.render("12:34:56", other, 0U, other_temperature, other_humidity, true);
  for (uint16_t index = 0; index < one.size(); ++index) {
    if (one.pixelAtIndex(index).r != other.pixelAtIndex(index).r) {
      return false;
    }
  }
  return true;
}

void test_clock_overlay_rounds_the_readings() {
  TEST_ASSERT_TRUE(look_the_same(21.6f, 47.7f, 22.0f, 48.0f));
  TEST_ASSERT_TRUE(look_the_same(21.4f, 48.4f, 21.0f, 48.0f));
  TEST_ASSERT_FALSE(look_the_same(21.4f, 48.0f, 21.6f, 48.0f));
}

void test_clock_overlay_skips_invalid_or_unknown_time() {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);
  lamp::effects::ClockOverlay overlay;

  overlay.render("bad", buffer, 0U, 0.0f, 0.0f, true);
  overlay.render("", buffer, 0U, 0.0f, 0.0f, true);

  for (uint16_t index = 0; index < buffer.size(); ++index) {
    const lamp::Rgb pixel = buffer.pixelAtIndex(index);
    TEST_ASSERT_EQUAL_UINT8(0, pixel.r);
    TEST_ASSERT_EQUAL_UINT8(0, pixel.g);
    TEST_ASSERT_EQUAL_UINT8(0, pixel.b);
  }
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_solid_color_effect_fills_entire_buffer);
  RUN_TEST(test_clock_overlay_renders_binary_columns_for_current_time);
  RUN_TEST(test_clock_overlay_rounds_the_readings);
  RUN_TEST(test_clock_overlay_skips_invalid_or_unknown_time);
  return UNITY_END();
}