#include <unity.h>

#include <vector>

#include "FrameBuffer.h"
#include "MatrixLayout.h"
#include "live/PixelStream.h"
#include "../support/AllocationLimit.h"

namespace {

using lamp::live::PixelStream;

constexpr uint8_t kPush = 0x01;
constexpr size_t kFirstPart = 1440;  // what a sender puts into one packet: 480 pixels

std::vector<uint8_t> packet(size_t offset, size_t length, uint8_t value, uint8_t flags = 0) {
  std::vector<uint8_t> bytes = {static_cast<uint8_t>(0x40 | flags), 1, 0x0B, 1, 0, 0,
                                static_cast<uint8_t>(offset >> 8), static_cast<uint8_t>(offset & 0xFF),
                                static_cast<uint8_t>(length >> 8), static_cast<uint8_t>(length & 0xFF)};
  bytes.resize(bytes.size() + length, value);
  return bytes;
}

// The small canvas of the lamp: a frame waits in the stream itself, what is on the lamp is not touched.
void send(PixelStream& stream, const std::vector<uint8_t>& bytes, uint32_t nowMs) {
  static lamp::MatrixLayout layout;
  lamp::FrameBuffer onTheLamp(layout);
  onTheLamp.fill(lamp::Rgb{1, 2, 3});
  TEST_ASSERT_FALSE(stream.take(bytes.data(), bytes.size(), nowMs, onTheLamp));
  TEST_ASSERT_EQUAL_UINT8(1, onTheLamp.getPixel(0, 0).r);
}

void sendFrame(PixelStream& stream, uint8_t value, uint32_t nowMs) {
  send(stream, packet(0, kFirstPart, value), nowMs);
  send(stream, packet(kFirstPart, PixelStream::kFrameBytes - kFirstPart, value, kPush), nowMs);
}

uint8_t shown(PixelStream& stream, uint32_t nowMs, int16_t row = 0, int16_t column = 0) {
  static lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  TEST_ASSERT_TRUE(stream.draw(nowMs, frame));
  return frame.getPixel(row, column).r;
}

void test_frame_is_shown_when_all_of_it_is_here() {
  PixelStream stream;
  send(stream, packet(0, kFirstPart, 40), 1000);
  TEST_ASSERT_FALSE(stream.isOn(1000));
  send(stream, packet(kFirstPart, 96, 90, kPush), 1001);
  TEST_ASSERT_TRUE(stream.isOn(1001));
  // 480 pixels are the first fifteen rows: the rest came with the second packet.
  TEST_ASSERT_EQUAL_UINT8(40, shown(stream, 1001, 0, 0));
  TEST_ASSERT_EQUAL_UINT8(40, shown(stream, 1001, 14, 31));
  TEST_ASSERT_EQUAL_UINT8(90, shown(stream, 1001, 15, 0));
}

void test_pixels_go_row_by_row_from_the_top() {
  PixelStream stream;
  std::vector<uint8_t> bytes = packet(0, 9, 0, kPush);
  const uint8_t pixels[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  std::copy(pixels, pixels + 9, bytes.begin() + 10);
  send(stream, bytes, 10);
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  stream.draw(10, frame);
  TEST_ASSERT_EQUAL_UINT8(1, frame.getPixel(0, 0).r);
  TEST_ASSERT_EQUAL_UINT8(5, frame.getPixel(0, 1).g);
  TEST_ASSERT_EQUAL_UINT8(9, frame.getPixel(0, 2).b);
}

void test_header_with_a_timecode_is_longer() {
  PixelStream stream;
  std::vector<uint8_t> bytes = packet(0, 3, 77, kPush | 0x10);
  bytes.insert(bytes.begin() + 10, 4, 0);
  send(stream, bytes, 10);
  TEST_ASSERT_EQUAL_UINT8(77, shown(stream, 10));
}

void test_everything_else_is_ignored() {
  PixelStream stream;
  std::vector<uint8_t> version = packet(0, 3, 1, kPush);
  version[0] = 0x81;
  std::vector<uint8_t> query = packet(0, 3, 1, kPush | 0x02);
  std::vector<uint8_t> rgbw = packet(0, 4, 1, kPush);
  rgbw[2] = 0x1B;
  std::vector<uint8_t> settings = packet(0, 3, 1, kPush);
  settings[3] = 250;
  std::vector<uint8_t> cut = packet(0, 3, 1, kPush);
  cut.resize(9);
  std::vector<uint8_t> headerOnly = packet(0, 300, 1, kPush);
  headerOnly.resize(10);
  std::vector<uint8_t> beyond = packet(PixelStream::kFrameBytes, 3, 1, kPush);
  std::vector<uint8_t> farBeyond = packet(0, 3, 1, kPush);
  farBeyond[4] = 0xFF;
  for (const auto& bytes : {version, query, rgbw, settings, cut, headerOnly, beyond, farBeyond, std::vector<uint8_t>()}) {
    send(stream, bytes, 10);
  }
  TEST_ASSERT_FALSE(stream.isOn(10));

  // More than a frame has room for, and less than was promised.
  send(stream, packet(PixelStream::kFrameBytes - 3, 300, 5, kPush), 20);
  std::vector<uint8_t> shortened = packet(0, 300, 6, kPush);
  shortened.resize(13);
  send(stream, shortened, 21);
  TEST_ASSERT_EQUAL_UINT8(5, shown(stream, 400, 15, 31));
  TEST_ASSERT_EQUAL_UINT8(6, shown(stream, 400, 0, 0));
  TEST_ASSERT_EQUAL_UINT8(0, shown(stream, 400, 0, 1));
}

void test_one_frame_melts_into_the_next() {
  PixelStream stream;
  sendFrame(stream, 0, 1000);
  sendFrame(stream, 200, 1040);
  TEST_ASSERT_EQUAL_UINT8(0, shown(stream, 1040));
  TEST_ASSERT_EQUAL_UINT8(100, shown(stream, 1060));
  TEST_ASSERT_EQUAL_UINT8(200, shown(stream, 1080));
  TEST_ASSERT_EQUAL_UINT8(200, shown(stream, 1500));
  // The next one is early: the way to it begins where the lamp is.
  sendFrame(stream, 100, 1100);
  sendFrame(stream, 0, 1120);
  const uint8_t half = shown(stream, 1120);
  TEST_ASSERT_UINT8_WITHIN(2, 167, half);
}

void test_silence_brings_the_picture_of_the_lamp_back() {
  PixelStream stream;
  sendFrame(stream, 50, 1000);
  TEST_ASSERT_TRUE(stream.isOn(1000 + PixelStream::kSilenceMs - 1));
  TEST_ASSERT_FALSE(stream.isOn(1000 + PixelStream::kSilenceMs));
  stream.tidy(1000 + PixelStream::kSilenceMs);
  sendFrame(stream, 60, 9000);  // and again, from nothing
  TEST_ASSERT_EQUAL_UINT8(60, shown(stream, 9000));
}

void test_farewell_ends_it_at_once() {
  PixelStream stream;
  sendFrame(stream, 50, 1000);
  send(stream, packet(0, 0, 0, kPush), 1010);
  TEST_ASSERT_FALSE(stream.isOn(1010));
}

void test_chosen_picture_is_not_painted_over() {
  PixelStream stream;
  stream.refuse(500);  // nobody was sending: nobody to refuse
  sendFrame(stream, 50, 1000);
  TEST_ASSERT_TRUE(stream.isOn(1000));
  stream.refuse(1010);
  uint32_t nowMs = 1010;
  for (; nowMs < 9000; nowMs += 40) sendFrame(stream, 50, nowMs);
  TEST_ASSERT_FALSE(stream.isOn(nowMs));
  // The sender has stopped and begins anew: he knows what he wants.
  nowMs += PixelStream::kSilenceMs;
  sendFrame(stream, 70, nowMs);
  TEST_ASSERT_TRUE(stream.isOn(nowMs));
}

void test_time_goes_round() {
  PixelStream stream;
  sendFrame(stream, 0, 0xFFFFFFF0U);
  sendFrame(stream, 200, 0x00000018U);  // 40 ms later
  TEST_ASSERT_TRUE(stream.isOn(0x00000018U));
  TEST_ASSERT_EQUAL_UINT8(100, shown(stream, 0x0000002CU));
}

void test_without_room_for_frames_the_lamp_keeps_its_picture() {
  PixelStream stream;
  {
    const testheap::Limit noRoom(PixelStream::kFrameBytes - 1);
    sendFrame(stream, 50, 1000);
    TEST_ASSERT_TRUE(testheap::refused > 0);
  }
  TEST_ASSERT_FALSE(stream.isOn(1000));
  sendFrame(stream, 70, 1100);  // There is room again: the stream starts as usual.
  TEST_ASSERT_TRUE(stream.isOn(1100));
  TEST_ASSERT_EQUAL_UINT8(70, shown(stream, 1100));
}

bool lessThanThreeFramesAreHeld() { return testheap::live < 3 * PixelStream::kFrameBytes; }

void test_a_stream_does_not_take_the_room_of_the_network() {
  PixelStream stream;
  lamp::networkRoomCheck() = lessThanThreeFramesAreHeld;
  sendFrame(stream, 50, 1000);
  const bool began = stream.isOn(1000);
  const size_t held = testheap::live;
  lamp::networkRoomCheck() = nullptr;
  TEST_ASSERT_FALSE(began);
  TEST_ASSERT_EQUAL_UINT32(0, held);
  sendFrame(stream, 70, 1100);
  TEST_ASSERT_TRUE(stream.isOn(1100));
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_frame_is_shown_when_all_of_it_is_here);
  RUN_TEST(test_pixels_go_row_by_row_from_the_top);
  RUN_TEST(test_header_with_a_timecode_is_longer);
  RUN_TEST(test_everything_else_is_ignored);
  RUN_TEST(test_one_frame_melts_into_the_next);
  RUN_TEST(test_silence_brings_the_picture_of_the_lamp_back);
  RUN_TEST(test_farewell_ends_it_at_once);
  RUN_TEST(test_chosen_picture_is_not_painted_over);
  RUN_TEST(test_time_goes_round);
  RUN_TEST(test_without_room_for_frames_the_lamp_keeps_its_picture);
  RUN_TEST(test_a_stream_does_not_take_the_room_of_the_network);
  return UNITY_END();
}
