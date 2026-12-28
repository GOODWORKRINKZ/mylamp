#include <unity.h>

#include "FrameBuffer.h"
#include "MatrixLayout.h"
#include "effects/Crossfade.h"
#include "../support/AllocationLimit.h"

using lamp::effects::Crossfade;

namespace {

constexpr lamp::Rgb kOld{200, 0, 40};
constexpr lamp::Rgb kNew{0, 100, 40};

const lamp::MatrixLayout g_layout;

// What the lamp shows `passed` ms after the old picture gave way to the new one.
lamp::Rgb shownAfter(uint32_t passed) {
  lamp::FrameBuffer frame(g_layout);
  frame.fill(kOld);
  Crossfade crossfade;
  crossfade.start(frame, 1000);
  frame.fill(kNew);
  crossfade.blend(frame, 1000 + passed);
  return frame.getPixel(3, 7);
}

void expectColor(lamp::Rgb expected, lamp::Rgb actual) {
  TEST_ASSERT_EQUAL_UINT8(expected.r, actual.r);
  TEST_ASSERT_EQUAL_UINT8(expected.g, actual.g);
  TEST_ASSERT_EQUAL_UINT8(expected.b, actual.b);
}

void test_the_old_picture_melts_into_the_new_one() {
  expectColor(kOld, shownAfter(0));
  const lamp::Rgb halfway = shownAfter(Crossfade::kDurationMs / 2);
  TEST_ASSERT_UINT8_WITHIN(2, 100, halfway.r);
  TEST_ASSERT_UINT8_WITHIN(2, 50, halfway.g);
  TEST_ASSERT_UINT8_WITHIN(1, 40, halfway.b);
  expectColor(kNew, shownAfter(Crossfade::kDurationMs));
}

void test_afterwards_the_frame_is_left_alone() {
  lamp::FrameBuffer frame(g_layout);
  frame.fill(kOld);
  Crossfade crossfade;
  crossfade.start(frame, 0);
  crossfade.blend(frame, Crossfade::kDurationMs);
  frame.fill(kNew);
  crossfade.blend(frame, Crossfade::kDurationMs / 2);  // Even if the clock of the lamp ran over.
  expectColor(kNew, frame.getPixel(0, 0));
}

void test_without_a_start_nothing_is_blended() {
  lamp::FrameBuffer frame(g_layout);
  frame.fill(kNew);
  Crossfade crossfade;
  crossfade.blend(frame, 0);
  expectColor(kNew, frame.getPixel(15, 31));
}

void test_without_room_for_a_copy_the_new_picture_simply_appears() {
  lamp::FrameBuffer frame(g_layout);
  frame.fill(kOld);
  Crossfade crossfade;
  {
    const testheap::Limit noRoom(16);
    crossfade.start(frame, 1000);
    TEST_ASSERT_EQUAL_UINT32(1, testheap::refused);
  }
  frame.fill(kNew);
  crossfade.blend(frame, 1000 + Crossfade::kDurationMs / 2);
  expectColor(kNew, frame.getPixel(3, 7));
}

void test_a_change_during_a_fade_keeps_the_copy_it_has() {
  lamp::FrameBuffer frame(g_layout);
  frame.fill(kOld);
  Crossfade crossfade;
  crossfade.start(frame, 0);
  frame.fill(kNew);
  const testheap::Limit noMoreMemory(0);
  crossfade.start(frame, 100);
  TEST_ASSERT_EQUAL_UINT32(0, testheap::refused);
  frame.fill(kOld);
  crossfade.blend(frame, 100);
  expectColor(kNew, frame.getPixel(3, 7));
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_old_picture_melts_into_the_new_one);
  RUN_TEST(test_afterwards_the_frame_is_left_alone);
  RUN_TEST(test_without_a_start_nothing_is_blended);
  RUN_TEST(test_without_room_for_a_copy_the_new_picture_simply_appears);
  RUN_TEST(test_a_change_during_a_fade_keeps_the_copy_it_has);
  return UNITY_END();
}
