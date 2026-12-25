#include <unity.h>

#include <string.h>

#include <string>
#include <vector>

#include "../support/FirmwareImageSample.h"
#include "update/FirmwareImageInspector.h"

namespace {

using lamp::test::buildFirmwareImage;
using lamp::update::FirmwareImageInspector;

void feedAll(FirmwareImageInspector& inspector, const std::vector<uint8_t>& image, size_t step) {
  for (size_t offset = 0; offset < image.size(); offset += step) {
    const size_t length = image.size() - offset < step ? image.size() - offset : step;
    inspector.feed(image.data() + offset, length);
  }
}

void test_own_firmware_is_accepted_in_pieces_of_any_size() {
  const std::vector<uint8_t> image = buildFirmwareImage();
  for (const size_t step : {1U, 7U, 36U, 1436U, 100000U}) {
    FirmwareImageInspector inspector;
    feedAll(inspector, image, step);
    TEST_ASSERT_TRUE(inspector.headerComplete());
    TEST_ASSERT_NULL(inspector.headerError());
    TEST_ASSERT_TRUE(inspector.hardwareMarkFound());
  }
}

void test_mark_names_the_hardware_of_this_build() {
  TEST_ASSERT_EQUAL_STRING("mylamp-hardware=c3-cylinder32x16;",
                           FirmwareImageInspector::hardwareMark());
}

void test_header_is_undecided_until_its_last_byte() {
  const std::vector<uint8_t> image = buildFirmwareImage();
  FirmwareImageInspector inspector;
  inspector.feed(image.data(), FirmwareImageInspector::kHeaderLength - 1);
  TEST_ASSERT_FALSE(inspector.headerComplete());
  inspector.feed(image.data() + FirmwareImageInspector::kHeaderLength - 1, 1);
  TEST_ASSERT_TRUE(inspector.headerComplete());
  TEST_ASSERT_NULL(inspector.headerError());
}

void test_not_an_application_is_refused() {
  std::vector<uint8_t> text(200, 'a');
  FirmwareImageInspector inspector;
  feedAll(inspector, text, 200);
  TEST_ASSERT_EQUAL_STRING("firmware-bad-header", inspector.headerError());
}

// "-full.bin" starts with the bootloader: the same magic byte and chip, but no descriptor.
void test_bootloader_is_refused() {
  std::vector<uint8_t> image = buildFirmwareImage();
  memset(image.data() + lamp::test::kDescriptorOffset, 0x11, 4);
  FirmwareImageInspector inspector;
  feedAll(inspector, image, 512);
  TEST_ASSERT_EQUAL_STRING("firmware-bad-header", inspector.headerError());
}

void test_firmware_for_another_chip_is_refused() {
  std::vector<uint8_t> image = buildFirmwareImage();
  image[lamp::test::kChipIdOffset] = 9;  // ESP32-S3
  FirmwareImageInspector inspector;
  feedAll(inspector, image, 512);
  TEST_ASSERT_EQUAL_STRING("firmware-other-chip", inspector.headerError());
}

void test_mark_of_other_hardware_is_not_ours() {
  const std::vector<uint8_t> image =
      buildFirmwareImage("mylamp-hardware=c3-cylinder16x16;", 3000);
  FirmwareImageInspector inspector;
  feedAll(inspector, image, 512);
  TEST_ASSERT_NULL(inspector.headerError());
  TEST_ASSERT_FALSE(inspector.hardwareMarkFound());
}

void test_mark_is_found_after_a_false_start() {
  const std::string mark = FirmwareImageInspector::hardwareMark();
  // The search is halfway through the mark when the real one begins.
  const std::vector<uint8_t> image = buildFirmwareImage(mark.substr(0, 16) + "m" + mark, 3000);
  FirmwareImageInspector inspector;
  feedAll(inspector, image, 1);
  TEST_ASSERT_TRUE(inspector.hardwareMarkFound());
}

void test_reset_forgets_the_previous_file() {
  FirmwareImageInspector inspector;
  feedAll(inspector, buildFirmwareImage(), 512);
  inspector.reset();
  TEST_ASSERT_FALSE(inspector.headerComplete());
  TEST_ASSERT_FALSE(inspector.hardwareMarkFound());
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_own_firmware_is_accepted_in_pieces_of_any_size);
  RUN_TEST(test_mark_names_the_hardware_of_this_build);
  RUN_TEST(test_header_is_undecided_until_its_last_byte);
  RUN_TEST(test_not_an_application_is_refused);
  RUN_TEST(test_bootloader_is_refused);
  RUN_TEST(test_firmware_for_another_chip_is_refused);
  RUN_TEST(test_mark_of_other_hardware_is_not_ours);
  RUN_TEST(test_mark_is_found_after_a_false_start);
  RUN_TEST(test_reset_forgets_the_previous_file);
  return UNITY_END();
}
