#include <unity.h>

#include <algorithm>
#include <vector>

#include "FrameBuffer.h"

namespace {

void test_set_pixel_uses_wrapped_y_coordinates() {
  // Y is the circumference (0..31) and wraps; X is the height (0..15) and does not.
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);
  const lamp::Rgb color{12, 34, 56};

  buffer.setPixel(0, 32, color);

  const uint16_t index = layout.toLinearIndex(0, 0);
  const lamp::Rgb physical = buffer.pixelAtIndex(index);
  TEST_ASSERT_EQUAL_UINT8(color.r, physical.r);
  TEST_ASSERT_EQUAL_UINT8(color.g, physical.g);
  TEST_ASSERT_EQUAL_UINT8(color.b, physical.b);
}

void test_clear_resets_all_pixels_to_black() {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);

  buffer.setPixel(1, 1, lamp::Rgb{1, 2, 3});
  buffer.setPixel(17, 4, lamp::Rgb{4, 5, 6});
  buffer.clear();

  for (uint16_t index = 0; index < buffer.size(); ++index) {
    const lamp::Rgb pixel = buffer.pixelAtIndex(index);
    TEST_ASSERT_EQUAL_UINT8(0, pixel.r);
    TEST_ASSERT_EQUAL_UINT8(0, pixel.g);
    TEST_ASSERT_EQUAL_UINT8(0, pixel.b);
  }
}

void test_fill_rect_fills_correct_area() {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);
  const lamp::Rgb red{255, 0, 0};

  buffer.fillRect(2, 3, 5, 2, red);

  for (uint8_t y = 3; y < 5; ++y) {
    for (uint8_t x = 2; x < 7; ++x) {
      const lamp::Rgb p = buffer.getPixel(x, y);
      TEST_ASSERT_EQUAL_UINT8(255, p.r);
      TEST_ASSERT_EQUAL_UINT8(0, p.g);
    }
  }
  // Pixel outside rect should be black.
  const lamp::Rgb outside = buffer.getPixel(1, 3);
  TEST_ASSERT_EQUAL_UINT8(0, outside.r);
}

void test_fill_rect_wraps_across_seam() {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);
  const lamp::Rgb green{0, 255, 0};

  // Rect spanning y=30..34 → wraps to columns 30,31,0,1,2.
  buffer.fillRect(0, 30, 1, 5, green);

  TEST_ASSERT_EQUAL_UINT8(0, buffer.getPixel(0, 30).r);   // green
  TEST_ASSERT_EQUAL_UINT8(255, buffer.getPixel(0, 30).g);
  TEST_ASSERT_EQUAL_UINT8(0, buffer.getPixel(0, 31).r);   // green
  TEST_ASSERT_EQUAL_UINT8(255, buffer.getPixel(0, 31).g);
  TEST_ASSERT_EQUAL_UINT8(0, buffer.getPixel(0, 0).r);    // green (wrapped!)
  TEST_ASSERT_EQUAL_UINT8(255, buffer.getPixel(0, 0).g);
  TEST_ASSERT_EQUAL_UINT8(0, buffer.getPixel(0, 2).r);    // green
  TEST_ASSERT_EQUAL_UINT8(255, buffer.getPixel(0, 2).g);
  // Pixel at y=3 should be black (outside rect).
  TEST_ASSERT_EQUAL_UINT8(0, buffer.getPixel(0, 3).r);
}

void test_fill_rect_y_out_of_bounds_noop() {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);
  buffer.fillRect(20, 0, 5, 10, lamp::Rgb{1, 2, 3});  // X (height) out of range
  // Should not crash; all pixels remain black.
  TEST_ASSERT_EQUAL_UINT8(0, buffer.getPixel(0, 0).r);
}

void test_draw_line_horizontal_wraps() {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);
  const lamp::Rgb white{255, 255, 255};

  // Line from y=30 to y=2 at height 5 (wraps across seam).
  buffer.drawLine(5, 30, 5, 2, white);

  TEST_ASSERT_EQUAL_UINT8(255, buffer.getPixel(5, 30).r);
  TEST_ASSERT_EQUAL_UINT8(255, buffer.getPixel(5, 31).r);
  TEST_ASSERT_EQUAL_UINT8(255, buffer.getPixel(5, 0).r);
  TEST_ASSERT_EQUAL_UINT8(255, buffer.getPixel(5, 1).r);
  TEST_ASSERT_EQUAL_UINT8(255, buffer.getPixel(5, 2).r);
}

void test_draw_circle_renders_pixels() {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);
  const lamp::Rgb blue{0, 0, 255};

  buffer.drawCircle(8, 16, 5, blue);

  // Point at radius distance around the circumference should be lit.
  const lamp::Rgb edge = buffer.getPixel(8, 21);
  TEST_ASSERT_EQUAL_UINT8(255, edge.b);

  // Point at the top (height) of the circle should be lit.
  const lamp::Rgb top = buffer.getPixel(3, 16);
  TEST_ASSERT_EQUAL_UINT8(255, top.b);

  // Point outside radius should be black.
  const lamp::Rgb outside = buffer.getPixel(8, 25);
  TEST_ASSERT_EQUAL_UINT8(0, outside.b);
}

void test_draw_circle_wraps_at_seam() {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer buffer(layout);
  const lamp::Rgb red{255, 0, 0};

  // Circle centred at y=0 (the seam of the cylinder).
  buffer.drawCircle(8, 0, 3, red);

  // Should have pixels at both y=0-3 AND y=29-31 (wrapped).
  bool foundLeft = false, foundRight = false;
  for (uint8_t x = 0; x < 16; ++x) {
    if (buffer.getPixel(x, 0).r == 255) foundLeft = true;
    if (buffer.getPixel(x, 31).r == 255) foundRight = true;
  }
  TEST_ASSERT_TRUE(foundLeft);
  TEST_ASSERT_TRUE(foundRight);
}

void test_angle_to_y_and_back() {
  lamp::MatrixLayout layout;

  TEST_ASSERT_EQUAL_UINT8(0, layout.angleToY(0.0f));
  TEST_ASSERT_EQUAL_UINT8(16, layout.angleToY(180.0f));
  TEST_ASSERT_EQUAL_UINT8(0, layout.angleToY(360.0f));
  TEST_ASSERT_EQUAL_UINT8(8, layout.angleToY(90.0f));
  TEST_ASSERT_EQUAL_UINT8(24, layout.angleToY(270.0f));
  TEST_ASSERT_EQUAL_UINT8(4, layout.angleToY(45.0f));

  // Round-trip.
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, layout.yToAngle(layout.angleToY(0.0f)));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 180.0f, layout.yToAngle(layout.angleToY(180.0f)));
}

void test_row_and_col_count() {
  lamp::MatrixLayout layout;
  TEST_ASSERT_EQUAL_UINT8(16, layout.rowCount());
  TEST_ASSERT_EQUAL_UINT8(32, layout.colCount());
}

// Every byte is where setPixel() would have put it, whatever the part of the frame.
void test_pasted_bytes_are_where_the_pixels_are() {
  const lamp::MatrixLayout layout;
  constexpr size_t kColumns = lamp::config::kLogicalHeight;
  constexpr size_t kBytes = static_cast<size_t>(lamp::config::kPixelCount) * 3U;
  std::vector<uint8_t> sent(kBytes);
  for (size_t i = 0; i < kBytes; ++i) sent[i] = static_cast<uint8_t>(1U + (i * 7U + i / 251U) % 255U);
  for (const size_t part : {static_cast<size_t>(1), static_cast<size_t>(100), static_cast<size_t>(1440), kBytes}) {
    lamp::FrameBuffer frame(layout);
    for (size_t offset = 0; offset < kBytes; offset += part) {
      frame.paste(sent.data() + offset, std::min(part, kBytes - offset), offset);
    }
    bool same = true;
    for (size_t i = 0; i < lamp::config::kPixelCount; ++i) {
      const lamp::Rgb pixel = frame.getPixel(static_cast<int16_t>(i / kColumns), static_cast<int16_t>(i % kColumns));
      same &= pixel.r == sent[3 * i] && pixel.g == sent[3 * i + 1] && pixel.b == sent[3 * i + 2];
    }
    TEST_ASSERT_TRUE(same);
  }
}

void test_what_does_not_fit_is_left_out_and_the_rest_is_not_touched() {
  const lamp::MatrixLayout layout;
  constexpr size_t kBytes = static_cast<size_t>(lamp::config::kPixelCount) * 3U;
  lamp::FrameBuffer frame(layout);
  frame.fill(lamp::Rgb{9, 9, 9});
  const std::vector<uint8_t> sent(30, 200);
  frame.paste(sent.data(), sent.size(), kBytes - 4);  // the last pixel and the blue of the one before it
  frame.paste(sent.data(), sent.size(), kBytes);
  frame.paste(sent.data(), 0, 0);
  const int16_t row = lamp::config::kLogicalWidth - 1;
  const int16_t column = lamp::config::kLogicalHeight - 1;
  TEST_ASSERT_EQUAL_UINT8(200, frame.getPixel(row, column).r);
  TEST_ASSERT_EQUAL_UINT8(200, frame.getPixel(row, column - 1).b);
  TEST_ASSERT_EQUAL_UINT8(9, frame.getPixel(row, column - 1).g);
  TEST_ASSERT_EQUAL_UINT8(9, frame.getPixel(0, 0).r);
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_set_pixel_uses_wrapped_y_coordinates);
  RUN_TEST(test_clear_resets_all_pixels_to_black);
  RUN_TEST(test_fill_rect_fills_correct_area);
  RUN_TEST(test_fill_rect_wraps_across_seam);
  RUN_TEST(test_fill_rect_y_out_of_bounds_noop);
  RUN_TEST(test_draw_line_horizontal_wraps);
  RUN_TEST(test_draw_circle_renders_pixels);
  RUN_TEST(test_draw_circle_wraps_at_seam);
  RUN_TEST(test_angle_to_y_and_back);
  RUN_TEST(test_row_and_col_count);
  RUN_TEST(test_pasted_bytes_are_where_the_pixels_are);
  RUN_TEST(test_what_does_not_fit_is_left_out_and_the_rest_is_not_touched);
  return UNITY_END();
}
