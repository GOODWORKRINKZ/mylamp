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

void test_a_permanently_oversized_layer_reclaims_scratch_only_at_retry_intervals() {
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
  // Two working sizes initially, then at most one replacement after each of the three
  // scheduled retries at frames 16, 32 and 48. No allocations on the intervening frames.
  TEST_ASSERT_TRUE(grants >= 2 && grants <= 5);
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

// With this placement the red and blue scratch windows are 16x16 and 38x38 cells.
// Each fits the test budget by itself; keeping both while growing does not.
const char* almostFullHeap() {
  return R"LUX(effect "two windows"
sprite dot {
  bitmap """
  #
  """
}
layer red {
  use dot
  x = 2.5
  y = 2
  scale = 14
  color rgb(200, 0, 0)
  smooth = 1
  z = 1
}
layer blue {
  use dot
  x = 16.5
  y = 22
  scale = 36
  color rgb(0, 0, 200)
  smooth = 1
  visible = 1 - step(1, t)
  z = 2
}
)LUX";
}

void test_retry_uses_the_whole_budget_and_one_buffer_then_serves_both_layers() {
  const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(almostFullHeap(), diagnostics));
  lamp::live::runtime::RuntimeContext context;
  bool held = true, recovered = true, redStayedSmooth = true;
  size_t granted, refused;
  {
    const testheap::Limit budget(32768, 32768);
    for (int i = 0; i < 64; ++i) {
      service.render(context, frame);  // The retry must work without advancing effect time.
      redStayedSmooth &= redAt(frame, 2, 4) == 100 && redAt(frame, 3, 4) == 200;
      const auto edge = frame.getPixel(24, 16).b;
      if (i < 16) held &= edge == 0;
      else recovered &= edge == 100;
      recovered &= frame.getPixel(24, 17).b == 200;
    }
    granted = testheap::granted;
    refused = testheap::refused;
  }
  TEST_ASSERT_TRUE(redStayedSmooth && held);
  TEST_ASSERT_TRUE_MESSAGE(recovered, "a buffer that fits alone never regained its soft edge");
  TEST_ASSERT_EQUAL_UINT32(2, granted);
  TEST_ASSERT_EQUAL_UINT32(1, refused);
}

// A heap where the network wants all that is left above this many bytes.
constexpr size_t kForPictures = 16 * 1024;
size_t g_heldBefore = 0;

bool networkHasItsShare() { return testheap::live - g_heldBefore <= kForPictures; }

struct NetworkShare {
  NetworkShare() {
    g_heldBefore = testheap::live;
    lamp::networkRoomCheck() = networkHasItsShare;
  }
  ~NetworkShare() { lamp::networkRoomCheck() = nullptr; }
};

void test_soft_edges_are_not_paid_for_with_the_room_of_the_network() {
  const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(almostFullHeap(), diagnostics));
  lamp::live::runtime::RuntimeContext context;
  bool redStayedSmooth = true, blueWasWhole = true, roomWasLeft = true;
  {
    const NetworkShare share;  // The window of the blue layer alone is 28 KB.
    for (int i = 0; i < 64; ++i) {
      service.render(context, frame);
      redStayedSmooth &= redAt(frame, 2, 4) == 100 && redAt(frame, 3, 4) == 200;
      blueWasWhole &= frame.getPixel(24, 16).b == 0 && frame.getPixel(24, 17).b == 200;
      roomWasLeft &= networkHasItsShare();
    }
  }
  TEST_ASSERT_TRUE(redStayedSmooth);
  TEST_ASSERT_TRUE_MESSAGE(blueWasWhole, "without its window a layer is drawn in whole pixels");
  TEST_ASSERT_TRUE_MESSAGE(roomWasLeft, "a window was kept although the network was left without room");
  for (int i = 0; i < 16; ++i) service.render(context, frame);
  TEST_ASSERT_EQUAL_UINT8(100, frame.getPixel(24, 16).b);  // There is room again.
}

void test_a_program_that_is_not_on_the_screen_holds_no_scratch() {
  const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(almostFullHeap(), diagnostics));
  lamp::live::runtime::RuntimeContext context;
  const size_t before = testheap::live;
  service.render(context, frame);
  TEST_ASSERT_TRUE(testheap::live > before);
  service.rest();
  TEST_ASSERT_EQUAL_UINT32(before, testheap::live);
  service.rest();
  service.render(context, frame);
  TEST_ASSERT_EQUAL_UINT8(100, frame.getPixel(24, 16).b);  // Its turn has come, and it is as it was.
  TEST_ASSERT_EQUAL_UINT8(100, redAt(frame, 2, 4));
}

void test_an_invisible_layer_does_not_trigger_a_speculative_retry() {
  const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(almostFullHeap(), diagnostics));
  lamp::live::runtime::RuntimeContext context;
  bool correct = true;
  size_t granted, refused;
  {
    const testheap::Limit budget(32768, 32768);
    service.render(context, frame);
    context.nowMs = 2000;  // Blue disappears before its scheduled retry.
    for (int i = 0; i < 64; ++i) {
      service.render(context, frame);
      correct &= redAt(frame, 2, 4) == 100 && frame.getPixel(24, 17).b == 0;
    }
    granted = testheap::granted;
    refused = testheap::refused;
  }
  TEST_ASSERT_TRUE(correct);
  TEST_ASSERT_EQUAL_UINT32(1, granted);
  TEST_ASSERT_EQUAL_UINT32(1, refused);
}

void test_a_permanently_oversized_backdrop_does_not_make_a_recovered_layer_flicker() {
  // Green is sorted before red and blue. It will never fit. Blue fits on its own;
  // once it recovers, every following frame must keep its fractional edge.
  const std::string scene = std::string(almostFullHeap()) + R"LUX(
layer backdrop {
  use dot
  x = 0.5
  y = 0
  scale = 64
  color rgb(0, 200, 0)
  smooth = 1
  z = 0
}
)LUX";
  const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(service.runTemporary(scene, diagnostics));
  lamp::live::runtime::RuntimeContext context;
  bool otherLayersCorrect = true, blueStayedSmooth = true;
  size_t granted, refused;
  {
    const testheap::Limit budget(32768, 32768);
    for (int i = 0; i < 64; ++i) {
      otherLayersCorrect &= service.render(context, frame);
      otherLayersCorrect &= frame.getPixel(0, 0).g == 0 && frame.getPixel(0, 1).g == 200;
      otherLayersCorrect &= redAt(frame, 2, 4) == 100 && frame.getPixel(24, 17).b == 200;
      if (i >= 16) blueStayedSmooth &= frame.getPixel(24, 16).b == 100;
    }
    granted = testheap::granted;
    refused = testheap::refused;
  }
  TEST_ASSERT_TRUE(otherLayersCorrect);
  TEST_ASSERT_TRUE_MESSAGE(blueStayedSmooth, "retrying the oversized layer made a recovered soft edge disappear");
  TEST_ASSERT_TRUE(granted >= 2 && granted <= 5);
  TEST_ASSERT_TRUE(refused >= 1 && refused <= 6);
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
  RUN_TEST(test_a_permanently_oversized_layer_reclaims_scratch_only_at_retry_intervals);
  RUN_TEST(test_a_large_layer_recovers_its_soft_edge_after_memory_returns);
  RUN_TEST(test_retry_uses_the_whole_budget_and_one_buffer_then_serves_both_layers);
  RUN_TEST(test_soft_edges_are_not_paid_for_with_the_room_of_the_network);
  RUN_TEST(test_a_program_that_is_not_on_the_screen_holds_no_scratch);
  RUN_TEST(test_an_invisible_layer_does_not_trigger_a_speculative_retry);
  RUN_TEST(test_a_permanently_oversized_backdrop_does_not_make_a_recovered_layer_flicker);
  return UNITY_END();
}
