#include <unity.h>

#include <math.h>

#include <string>
#include <vector>

#include "FrameBuffer.h"
#include "../support/AllocationLimit.h"
#include "MatrixLayout.h"
#include "live/runtime/LiveProgramService.h"
#include "live/runtime/RuntimeContext.h"
#include "update/GitHubReleaseParser.h"
#include "web/StatusJsonBuilder.h"

// Runs in the environment native-flat, with the board test/boards/FlatPanel.h.

namespace {

constexpr int16_t kSide = 64;

lamp::FrameBuffer draw(const std::string& source) {
  static const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(source, diagnostics));
  TEST_ASSERT_TRUE(service.render(lamp::live::runtime::RuntimeContext{}, frame, nullptr, ""));
  return frame;
}

// The canvas is turned on its side: the first number goes down, the second along the row.
uint8_t redAt(const lamp::FrameBuffer& frame, int16_t x, int16_t y) {
  return frame.getPixel(y, x).r;
}

std::string blockAt(const std::string& x, const std::string& more = "") {
  return "effect \"block\"\nsprite px {\n  bitmap \"\"\"\n##\n##\n\"\"\"\n}\n"
         "layer one {\n  use px\n  color rgb(255, 0, 0)\n  x = " + x + "\n  y = 10\n  scale = 4\n" + more + "}\n";
}

void test_every_pixel_has_a_place_of_its_own() {
  const lamp::MatrixLayout layout;
  std::vector<bool> taken(static_cast<size_t>(kSide) * kSide, false);
  for (int16_t row = 0; row < kSide; ++row) {
    for (int16_t column = 0; column < kSide; ++column) {
      const uint16_t index = layout.toLinearIndex(row, column);
      TEST_ASSERT_TRUE(index < taken.size());
      TEST_ASSERT_FALSE(taken[index]);
      taken[index] = true;
    }
  }
}

void test_there_is_nothing_behind_the_edge() {
  const lamp::MatrixLayout layout;
  TEST_ASSERT_EQUAL_UINT16(lamp::MatrixLayout::kInvalidIndex, layout.toLinearIndex(0, -1));
  TEST_ASSERT_EQUAL_UINT16(lamp::MatrixLayout::kInvalidIndex, layout.toLinearIndex(0, kSide));
  TEST_ASSERT_EQUAL_UINT16(lamp::MatrixLayout::kInvalidIndex, layout.toLinearIndex(kSide, 0));
}

void test_what_leaves_on_the_right_does_not_come_back_on_the_left() {
  for (const char* smooth : {"  smooth = 0\n", "  smooth = 1\n"}) {
    const lamp::FrameBuffer frame = draw(blockAt("60", smooth));
    TEST_ASSERT_EQUAL_UINT8(255, redAt(frame, 60, 12));
    TEST_ASSERT_EQUAL_UINT8(255, redAt(frame, 63, 12));
    for (int16_t x = 0; x < 8; ++x) {
      TEST_ASSERT_EQUAL_UINT8(0, redAt(frame, x, 12));
    }
  }
}

void test_what_is_far_away_is_not_seen() {
  for (const char* x : {"-8", "64", "1000000000", "-1000000000"}) {
    const lamp::FrameBuffer frame = draw(blockAt(x));
    for (int16_t column = 0; column < kSide; ++column) {
      TEST_ASSERT_EQUAL_UINT8(0, redAt(frame, column, 12));
    }
  }
}

void test_distance_goes_straight() {
  const lamp::FrameBuffer frame = draw(
      "effect \"distance\"\nsprite px {\n  bitmap \"\"\"\n##\n##\n\"\"\"\n}\n"
      "layer one {\n  use px\n  color rgb(dist(x, y, 0, 0) * 2, 0, 0)\n  x = 0\n  y = 0\n  scale = 32\n}\n");
  for (const int16_t x : {static_cast<int16_t>(0), static_cast<int16_t>(20), static_cast<int16_t>(63)}) {
    for (const int16_t y : {static_cast<int16_t>(0), static_cast<int16_t>(33), static_cast<int16_t>(63)}) {
      const double expected = 2.0 * sqrt(static_cast<double>(x) * x + static_cast<double>(y) * y);
      TEST_ASSERT_UINT8_WITHIN(1, static_cast<uint8_t>(expected + 0.5), redAt(frame, x, y));
    }
  }
}

void test_a_line_takes_the_straight_way() {
  const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  frame.drawLine(5, 2, 5, 61, lamp::Rgb{9, 0, 0});
  TEST_ASSERT_EQUAL_UINT8(9, redAt(frame, 32, 5));
  TEST_ASSERT_EQUAL_UINT8(0, redAt(frame, 0, 5));
}

void test_status_tells_what_the_canvas_is_like() {
  lamp::web::StatusSnapshot snapshot;
  snapshot.guest = "{\"mood\":\"calm\"}";
  const std::string json = lamp::web::buildStatusJson(snapshot);
  for (const char* field : {"\"product\":\"flatpanel\"", "\"canvasWidth\":64", "\"canvasHeight\":64",
                            "\"canvasIsRound\":false", "\"guest\":{\"mood\":\"calm\"}"}) {
    TEST_ASSERT_TRUE_MESSAGE(json.find(field) != std::string::npos, field);
  }
}

void test_an_update_is_looked_for_by_the_name_of_the_product() {
  const char* releases = R"json({"tag_name": "v0.2.0", "draft": false, "prerelease": false, "assets": [
    {"name": "mylamp-esp32-flat64-v0.2.0-release.bin", "browser_download_url": "https://example.com/lamp"},
    {"name": "flatpanel-esp32-flat64-v0.2.0-release.bin", "browser_download_url": "https://example.com/panel"},
    {"name": "flatpanel-esp32-flat64-v0.2.0-release.bin.sha256", "browser_download_url": "https://example.com/sum"}
  ]})json";
  const lamp::update::FirmwareReleaseInfo info =
      lamp::update::GitHubReleaseParser().parse(releases, "v0.1.0", "stable", "esp32-flat64");
  TEST_ASSERT_EQUAL_STRING("https://example.com/panel", info.assetUrl.c_str());
}

// The blue layer does not fit the test heap. The two red neighbours have different,
// small footprints; the larger of the two is first encountered *after* the refusal.
const char* mixedSmoothSizes() {
  return R"LUX(effect "mixed smooth areas"
sprite dot {
  bitmap """
  #
  """
}
layer small {
  use dot
  x = 2.5
  y = 2
  color rgb(200, 0, 0)
  smooth = 1
  z = 1
}
layer large {
  use dot
  x = 8.5
  y = 8
  scale = 64
  color rgb(0, 0, 200)
  smooth = 1
  z = 2
}
layer medium {
  use dot
  x = 20.5
  y = 2
  scale = 3
  color rgb(200, 0, 0)
  smooth = 1
  z = 3
}
)LUX";
}

void test_a_large_layer_that_does_not_fit_does_not_reallocate_its_small_neighbours() {
  const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(mixedSmoothSizes(), diagnostics));

  size_t grants, refusals;
  bool correct = true;
  {
    const testheap::Limit onlySmallBuffers(1024);
    for (uint32_t i = 0; i < 64; ++i) {
      lamp::live::runtime::RuntimeContext context;
      context.nowMs = 50 * i;
      correct &= service.render(context, frame);
      correct &= redAt(frame, 2, 2) == 100 && redAt(frame, 3, 2) == 100;
      correct &= redAt(frame, 20, 2) == 100 && redAt(frame, 21, 2) == 200;
      correct &= frame.getPixel(9, 8).b == 0 && frame.getPixel(9, 9).b == 200;
    }
    grants = testheap::granted;
    refusals = testheap::refused;
  }
  TEST_ASSERT_TRUE(correct);
  // One successful allocation per distinct small size, not one per frame.
  TEST_ASSERT_EQUAL_UINT32(2, grants);
  TEST_ASSERT_TRUE(refusals >= 1 && refusals <= 4);
}

void test_a_large_layer_recovers_its_soft_edge_after_memory_returns() {
  const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(mixedSmoothSizes(), diagnostics));

  lamp::live::runtime::RuntimeContext context;
  {
    const testheap::Limit onlySmallBuffers(1024);
    service.render(context, frame);
  }
  TEST_ASSERT_EQUAL_UINT8(0, frame.getPixel(9, 8).b);
  // No restart, new command or wall clock is required for the full layer to be retried.
  for (int i = 0; i < 16; ++i) service.render(context, frame);
  TEST_ASSERT_EQUAL_UINT8(100, frame.getPixel(9, 8).b);
  TEST_ASSERT_EQUAL_UINT8(200, frame.getPixel(9, 9).b);
  TEST_ASSERT_EQUAL_UINT8(100, redAt(frame, 2, 2));
  TEST_ASSERT_EQUAL_UINT8(100, redAt(frame, 20, 2));
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_pixel_has_a_place_of_its_own);
  RUN_TEST(test_there_is_nothing_behind_the_edge);
  RUN_TEST(test_what_leaves_on_the_right_does_not_come_back_on_the_left);
  RUN_TEST(test_what_is_far_away_is_not_seen);
  RUN_TEST(test_distance_goes_straight);
  RUN_TEST(test_a_line_takes_the_straight_way);
  RUN_TEST(test_status_tells_what_the_canvas_is_like);
  RUN_TEST(test_an_update_is_looked_for_by_the_name_of_the_product);
  RUN_TEST(test_a_large_layer_that_does_not_fit_does_not_reallocate_its_small_neighbours);
  RUN_TEST(test_a_large_layer_recovers_its_soft_edge_after_memory_returns);
  return UNITY_END();
}
