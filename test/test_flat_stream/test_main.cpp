#include <unity.h>

#include <algorithm>
#include <vector>

#include "../support/AllocationLimit.h"
#include "FrameBuffer.h"
#include "MatrixLayout.h"
#include "live/PixelStream.h"

// Runs in the environment native-flat, with the board test/boards/FlatPanel.h: 64 × 64, twelve
// kilobytes a frame, nine packets. No memory for a stream of its own there.

namespace {

using lamp::live::PixelStream;

constexpr uint8_t kPush = 0x01;
constexpr size_t kPart = 1440;  // what a sender puts into one packet: 480 pixels
constexpr size_t kParts = (PixelStream::kFrameBytes + kPart - 1) / kPart;

struct Lamp {
  lamp::MatrixLayout layout;
  lamp::FrameBuffer canvas{layout};
  PixelStream stream;

  bool send(const std::vector<uint8_t>& bytes, uint32_t nowMs) {
    return stream.take(bytes.data(), bytes.size(), nowMs, canvas);
  }
  uint8_t red(int16_t row, int16_t column) const { return canvas.getPixel(row, column).r; }
};

std::vector<uint8_t> packet(size_t offset, size_t length, uint8_t value, uint8_t flags = 0) {
  std::vector<uint8_t> bytes = {static_cast<uint8_t>(0x40 | flags), 1, 0x0B, 1,
                                0, 0, static_cast<uint8_t>(offset >> 8), static_cast<uint8_t>(offset & 0xFF),
                                static_cast<uint8_t>(length >> 8), static_cast<uint8_t>(length & 0xFF)};
  bytes.resize(bytes.size() + length, value);
  return bytes;
}

std::vector<uint8_t> part(size_t number, uint8_t value) {
  const size_t offset = number * kPart;
  const bool last = number + 1 == kParts;
  return packet(offset, last ? PixelStream::kFrameBytes - offset : kPart, value, last ? kPush : 0);
}

// True when the last packet of the frame has said that the frame is whole.
bool sendFrame(Lamp& lamp, uint8_t value, uint32_t nowMs) {
  bool whole = false;
  for (size_t number = 0; number < kParts; ++number) {
    TEST_ASSERT_FALSE_MESSAGE(whole, "a frame was whole before its last packet");
    whole = lamp.send(part(number, value), nowMs);
  }
  return whole;
}

void test_a_frame_goes_to_the_lights_once_and_only_whole() {
  Lamp lamp;
  for (size_t number = 0; number + 1 < kParts; ++number) {
    TEST_ASSERT_FALSE(lamp.send(part(number, 50), 1000));
    TEST_ASSERT_FALSE(lamp.stream.isOn(1000));
    TEST_ASSERT_TRUE(lamp.stream.holds(1000));  // Nobody else draws over what has come.
    TEST_ASSERT_FALSE(lamp.stream.draw(1000, lamp.canvas));
  }
  TEST_ASSERT_TRUE(lamp.send(part(kParts - 1, 60), 1002));
  TEST_ASSERT_TRUE(lamp.stream.isOn(1002));
  TEST_ASSERT_TRUE(lamp.stream.draw(1002, lamp.canvas));
  TEST_ASSERT_FALSE(lamp.stream.draw(1003, lamp.canvas));
  TEST_ASSERT_EQUAL_UINT8(50, lamp.red(0, 0));
  TEST_ASSERT_EQUAL_UINT8(50, lamp.red(59, 63));  // 8 × 480 pixels are the first sixty rows.
  TEST_ASSERT_EQUAL_UINT8(60, lamp.red(60, 0));
  TEST_ASSERT_EQUAL_UINT8(60, lamp.red(63, 63));
}

void test_the_lights_wait_for_the_whole_of_the_next_frame_too() {
  Lamp lamp;
  TEST_ASSERT_TRUE(sendFrame(lamp, 50, 1000));
  TEST_ASSERT_TRUE(lamp.stream.draw(1000, lamp.canvas));
  lamp.send(part(0, 90), 1040);
  TEST_ASSERT_TRUE(lamp.stream.isOn(1040));
  TEST_ASSERT_FALSE(lamp.stream.draw(1040, lamp.canvas));
}

void test_pixels_go_row_by_row_and_a_part_may_split_one() {
  Lamp lamp;
  std::vector<uint8_t> first = packet(63 * 3, 4, 0);
  std::vector<uint8_t> second = packet(63 * 3 + 4, 2, 0, kPush);
  const uint8_t colors[6] = {1, 2, 3, 4, 5, 6};
  std::copy(colors, colors + 4, first.begin() + 10);
  std::copy(colors + 4, colors + 6, second.begin() + 10);
  lamp.send(first, 10);
  TEST_ASSERT_TRUE(lamp.send(second, 10));
  TEST_ASSERT_EQUAL_UINT8(1, lamp.canvas.getPixel(0, 63).r);
  TEST_ASSERT_EQUAL_UINT8(3, lamp.canvas.getPixel(0, 63).b);
  TEST_ASSERT_EQUAL_UINT8(4, lamp.canvas.getPixel(1, 0).r);
  TEST_ASSERT_EQUAL_UINT8(5, lamp.canvas.getPixel(1, 0).g);
  TEST_ASSERT_EQUAL_UINT8(6, lamp.canvas.getPixel(1, 0).b);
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

void test_the_previous_picture_does_not_look_through() {
  Lamp lamp;
  lamp.canvas.fill(lamp::Rgb{200, 200, 200});
  TEST_ASSERT_TRUE(lamp.send(packet(0, 3, 7, kPush), 10));
  TEST_ASSERT_EQUAL_UINT8(7, lamp.red(0, 0));
  TEST_ASSERT_EQUAL_UINT8(0, lamp.red(0, 1));
  TEST_ASSERT_EQUAL_UINT8(0, lamp.red(63, 63));
  // From then on what is not sent stays as it was: some senders tell only what has changed.
  TEST_ASSERT_TRUE(lamp.send(packet(3, 3, 9, kPush), 50));
  TEST_ASSERT_EQUAL_UINT8(7, lamp.red(0, 0));
  TEST_ASSERT_EQUAL_UINT8(9, lamp.red(0, 1));
}

void test_it_takes_no_memory_at_all() {
  Lamp lamp;
  const testheap::Limit noRoom(0);
  TEST_ASSERT_TRUE(sendFrame(lamp, 50, 1000));
  TEST_ASSERT_TRUE(lamp.stream.isOn(1000));
  TEST_ASSERT_EQUAL_UINT32(0, testheap::refused);
  TEST_ASSERT_EQUAL_UINT32(0, testheap::granted);
}

void test_what_is_not_a_part_of_a_frame_does_not_touch_the_picture() {
  Lamp lamp;
  lamp.canvas.fill(lamp::Rgb{200, 200, 200});
  std::vector<uint8_t> query = packet(0, 3, 1, kPush | 0x02);
  std::vector<uint8_t> settings = packet(0, 3, 1, kPush);
  settings[3] = 250;
  const std::vector<uint8_t> beyond = packet(PixelStream::kFrameBytes, 3, 1, kPush);
  const std::vector<uint8_t> goodbye = packet(0, 0, 0, kPush);
  for (const auto& bytes : {query, settings, beyond, goodbye, std::vector<uint8_t>()}) {
    TEST_ASSERT_FALSE(lamp.send(bytes, 10));
    TEST_ASSERT_FALSE(lamp.stream.holds(10));
  }
  TEST_ASSERT_EQUAL_UINT8(200, lamp.red(0, 0));
}

void test_who_never_finishes_a_frame_does_not_stop_the_lamp() {
  Lamp lamp;
  uint32_t nowMs = 1000;
  for (; nowMs < 1000 + PixelStream::kFirstFrameMs; nowMs += 20) {
    lamp.send(part(0, 50), nowMs);
    lamp.stream.tidy(nowMs);
    TEST_ASSERT_TRUE(lamp.stream.holds(nowMs));
  }
  lamp.stream.tidy(nowMs);
  TEST_ASSERT_FALSE(lamp.stream.holds(nowMs));
  lamp.canvas.fill(lamp::Rgb{200, 200, 200});  // The lamp draws again.
  for (; nowMs < 6000; nowMs += 20) {
    lamp.send(part(0, 50), nowMs);
    lamp.stream.tidy(nowMs);
    TEST_ASSERT_FALSE(lamp.stream.holds(nowMs));
  }
  TEST_ASSERT_EQUAL_UINT8(200, lamp.red(0, 0));
  nowMs += PixelStream::kSilenceMs;
  TEST_ASSERT_TRUE(sendFrame(lamp, 70, nowMs));  // He begins anew, and properly.
  TEST_ASSERT_TRUE(lamp.stream.isOn(nowMs));
}

void test_a_lost_end_of_the_first_frame_is_forgiven() {
  Lamp lamp;
  for (size_t number = 0; number + 3 < kParts; ++number) lamp.send(part(number, 50), 1000);  // six got through
  lamp.stream.tidy(1030);
  TEST_ASSERT_TRUE(lamp.stream.holds(1030));
  TEST_ASSERT_TRUE(sendFrame(lamp, 60, 1040));
  TEST_ASSERT_TRUE(lamp.stream.draw(1040, lamp.canvas));
  TEST_ASSERT_EQUAL_UINT8(60, lamp.red(0, 0));
}

void test_a_chosen_picture_is_not_painted_over() {
  Lamp lamp;
  sendFrame(lamp, 50, 1000);
  lamp.stream.refuse(1010);
  TEST_ASSERT_FALSE(lamp.stream.holds(1010));
  TEST_ASSERT_FALSE(lamp.stream.draw(1010, lamp.canvas));
  lamp.canvas.fill(lamp::Rgb{200, 200, 200});
  uint32_t nowMs = 1010;
  for (; nowMs < 9000; nowMs += 40) TEST_ASSERT_FALSE(sendFrame(lamp, 50, nowMs));
  TEST_ASSERT_EQUAL_UINT8(200, lamp.red(0, 0));
  TEST_ASSERT_FALSE(lamp.stream.holds(nowMs));
  nowMs += PixelStream::kSilenceMs;
  TEST_ASSERT_TRUE(sendFrame(lamp, 70, nowMs));
}

void test_a_choice_made_while_the_first_frame_is_coming_wins_as_well() {
  Lamp lamp;
  lamp.send(part(0, 50), 1000);
  lamp.stream.refuse(1001);
  for (size_t number = 1; number < kParts; ++number) TEST_ASSERT_FALSE(lamp.send(part(number, 50), 1002));
  TEST_ASSERT_FALSE(lamp.stream.holds(1002));
}

void test_silence_and_a_goodbye_give_the_canvas_back() {
  Lamp lamp;
  sendFrame(lamp, 50, 1000);
  TEST_ASSERT_TRUE(lamp.stream.holds(1000 + PixelStream::kSilenceMs - 1));
  TEST_ASSERT_FALSE(lamp.stream.holds(1000 + PixelStream::kSilenceMs));
  sendFrame(lamp, 60, 9000);  // and again
  TEST_ASSERT_TRUE(lamp.stream.isOn(9000));
  TEST_ASSERT_FALSE(lamp.send(packet(0, 0, 0, kPush), 9010));
  TEST_ASSERT_FALSE(lamp.stream.holds(9010));
}

void test_time_goes_round() {
  Lamp lamp;
  for (size_t number = 0; number + 1 < kParts; ++number) lamp.send(part(number, 50), 0xFFFFFFF0U);
  lamp.stream.tidy(0x00000018U);  // 40 ms later
  TEST_ASSERT_TRUE(lamp.send(part(kParts - 1, 50), 0x00000018U));
  TEST_ASSERT_TRUE(lamp.stream.isOn(0x00000020U));
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_frame_goes_to_the_lights_once_and_only_whole);
  RUN_TEST(test_the_lights_wait_for_the_whole_of_the_next_frame_too);
  RUN_TEST(test_pixels_go_row_by_row_and_a_part_may_split_one);
  RUN_TEST(test_pasted_bytes_are_where_the_pixels_are);
  RUN_TEST(test_what_does_not_fit_is_left_out_and_the_rest_is_not_touched);
  RUN_TEST(test_the_previous_picture_does_not_look_through);
  RUN_TEST(test_it_takes_no_memory_at_all);
  RUN_TEST(test_what_is_not_a_part_of_a_frame_does_not_touch_the_picture);
  RUN_TEST(test_who_never_finishes_a_frame_does_not_stop_the_lamp);
  RUN_TEST(test_a_lost_end_of_the_first_frame_is_forgiven);
  RUN_TEST(test_a_chosen_picture_is_not_painted_over);
  RUN_TEST(test_a_choice_made_while_the_first_frame_is_coming_wins_as_well);
  RUN_TEST(test_silence_and_a_goodbye_give_the_canvas_back);
  RUN_TEST(test_time_goes_round);
  return UNITY_END();
}
