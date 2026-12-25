#include <unity.h>

#include "FrameBuffer.h"
#include "MatrixLayout.h"
#include "effects/ProgressColumn.h"

namespace {

constexpr int16_t kRows = lamp::config::kLogicalWidth;
constexpr int16_t kColumns = lamp::config::kLogicalHeight;
constexpr int16_t kLowestRow = kRows - 1;

const lamp::MatrixLayout g_layout;

bool isLit(const lamp::FrameBuffer& frameBuffer, int16_t row, int16_t column) {
  const lamp::Rgb pixel = frameBuffer.getPixel(row, column);
  return pixel.r != 0 || pixel.g != 0 || pixel.b != 0;
}

int countLit(const lamp::FrameBuffer& frameBuffer) {
  int lit = 0;
  for (int16_t row = 0; row < kRows; ++row) {
    for (int16_t column = 0; column < kColumns; ++column) {
      lit += isLit(frameBuffer, row, column) ? 1 : 0;
    }
  }
  return lit;
}

void test_half_done_fills_the_lower_half() {
  lamp::FrameBuffer frameBuffer(g_layout);
  lamp::effects::renderProgressColumn(frameBuffer, 700000, 1400000);

  TEST_ASSERT_EQUAL_INT(kRows * kColumns / 2, countLit(frameBuffer));
  for (int16_t column = 0; column < kColumns; ++column) {
    TEST_ASSERT_TRUE(isLit(frameBuffer, kLowestRow, column));
    TEST_ASSERT_TRUE(isLit(frameBuffer, kRows / 2, column));
    TEST_ASSERT_FALSE(isLit(frameBuffer, kRows / 2 - 1, column));
    TEST_ASSERT_FALSE(isLit(frameBuffer, 0, column));
  }
}

void test_a_ring_fills_one_pixel_after_another() {
  lamp::FrameBuffer frameBuffer(g_layout);
  lamp::effects::renderProgressColumn(frameBuffer, 3, kRows * kColumns);

  TEST_ASSERT_EQUAL_INT(3, countLit(frameBuffer));
  TEST_ASSERT_TRUE(isLit(frameBuffer, kLowestRow, 2));
}

void test_start_is_dark_and_the_end_is_full() {
  lamp::FrameBuffer frameBuffer(g_layout);
  frameBuffer.fill(lamp::Rgb{200, 200, 200});
  lamp::effects::renderProgressColumn(frameBuffer, 0, 1400000);
  TEST_ASSERT_EQUAL_INT(0, countLit(frameBuffer));

  lamp::effects::renderProgressColumn(frameBuffer, 1400000, 1400000);
  TEST_ASSERT_EQUAL_INT(kRows * kColumns, countLit(frameBuffer));
}

void test_more_than_everything_stays_inside_the_cylinder() {
  lamp::FrameBuffer frameBuffer(g_layout);
  lamp::effects::renderProgressColumn(frameBuffer, 3000000, 1400000);
  TEST_ASSERT_EQUAL_INT(kRows * kColumns, countLit(frameBuffer));
}

void test_unknown_length_walks_one_dot_around_the_bottom() {
  lamp::FrameBuffer frameBuffer(g_layout);
  lamp::effects::renderProgressColumn(frameBuffer, 0, 0);
  TEST_ASSERT_EQUAL_INT(1, countLit(frameBuffer));
  TEST_ASSERT_TRUE(isLit(frameBuffer, kLowestRow, 0));

  lamp::effects::renderProgressColumn(frameBuffer, 4096U * 33U, 0);
  TEST_ASSERT_EQUAL_INT(1, countLit(frameBuffer));
  TEST_ASSERT_TRUE(isLit(frameBuffer, kLowestRow, 1));
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_half_done_fills_the_lower_half);
  RUN_TEST(test_a_ring_fills_one_pixel_after_another);
  RUN_TEST(test_start_is_dark_and_the_end_is_full);
  RUN_TEST(test_more_than_everything_stays_inside_the_cylinder);
  RUN_TEST(test_unknown_length_walks_one_dot_around_the_bottom);
  return UNITY_END();
}
