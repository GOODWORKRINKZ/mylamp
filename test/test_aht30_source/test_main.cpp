#include <unity.h>

#include <math.h>

#include <vector>

#include "sensors/Aht30Source.h"
#include "sensors/II2cBus.h"

namespace {

using lamp::sensors::Aht30Source;
using lamp::sensors::SensorSample;

// An AHT30 on the bus, as its datasheet describes it.
class Chip : public lamp::sensors::II2cBus {
 public:
  bool write(uint8_t address, const uint8_t* bytes, size_t count) override {
    if (!present || address != 0x38) {
      return false;
    }
    const std::vector<uint8_t> command(bytes, bytes + count);
    if (command == std::vector<uint8_t>{0xAC, 0x33, 0x00}) {
      ++measurements;
      measuredC = airC;
      measuredPercent = airPercent;
      busy = slow;
    } else if (command == std::vector<uint8_t>{0xBE, 0x08, 0x00}) {
      calibrated = true;
    } else {
      TEST_FAIL_MESSAGE("the chip does not know this command");
    }
    return true;
  }

  bool read(uint8_t address, uint8_t* bytes, size_t count) override {
    if (!present || address != 0x38) {
      return false;
    }
    const uint32_t humidity = static_cast<uint32_t>(lroundf(measuredPercent / 100.0f * 1048576.0f));
    const uint32_t temperature =
        static_cast<uint32_t>(lroundf((measuredC + 50.0f) / 200.0f * 1048576.0f));
    uint8_t answer[7] = {static_cast<uint8_t>((busy ? 0x80 : 0) | 0x10 | (calibrated ? 0x08 : 0)),
                         static_cast<uint8_t>(humidity >> 12),
                         static_cast<uint8_t>(humidity >> 4),
                         static_cast<uint8_t>((humidity << 4) | (temperature >> 16)),
                         static_cast<uint8_t>(temperature >> 8),
                         static_cast<uint8_t>(temperature),
                         0};
    answer[6] = lamp::sensors::aht30Checksum(answer, 6);
    answer[4] ^= noise;
    for (size_t index = 0; index < count; ++index) {
      bytes[index] = index < sizeof(answer) ? answer[index] : 0xFF;
    }
    return true;
  }

  bool present = true;
  bool calibrated = true;
  bool slow = false;
  bool busy = false;
  uint8_t noise = 0;
  float airC = 24.02f;
  float airPercent = 30.09f;
  float measuredC = 0.0f;
  float measuredPercent = 0.0f;
  int measurements = 0;
};

void assertSample(float temperatureC, float humidityPercent, const SensorSample& sample) {
  TEST_ASSERT_TRUE(sample.readOk);
  TEST_ASSERT_TRUE(sample.available);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, temperatureC, sample.temperatureC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, humidityPercent, sample.humidityPercent);
}

void assertNothing(const SensorSample& sample) {
  TEST_ASSERT_FALSE(sample.readOk);
  TEST_ASSERT_FALSE(sample.available);
}

void test_checksum_is_the_one_of_the_datasheet() {
  // The check value of CRC-8/NRSC-5, which is this very checksum.
  const uint8_t digits[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  TEST_ASSERT_EQUAL_HEX8(0xF7, lamp::sensors::aht30Checksum(digits, sizeof(digits)));
}

void test_every_call_takes_what_the_previous_one_asked_for() {
  Chip chip;
  Aht30Source source(chip);
  assertNothing(source.read());
  TEST_ASSERT_EQUAL_INT(1, chip.measurements);

  chip.airC = -5.5f;
  chip.airPercent = 91.25f;
  assertSample(24.02f, 30.09f, source.read());
  assertSample(-5.5f, 91.25f, source.read());
  TEST_ASSERT_EQUAL_INT(3, chip.measurements);
}

void test_edges_of_the_scale() {
  Chip chip;
  Aht30Source source(chip);
  chip.airC = -50.0f;
  chip.airPercent = 0.0f;
  source.read();
  chip.airC = 149.99f;
  chip.airPercent = 99.99f;
  assertSample(-50.0f, 0.0f, source.read());
  assertSample(149.99f, 99.99f, source.read());
}

void test_garbled_answer_is_not_a_temperature() {
  Chip chip;
  Aht30Source source(chip);
  source.read();
  chip.noise = 0x40;
  assertNothing(source.read());
  chip.noise = 0;
  assertSample(24.02f, 30.09f, source.read());
}

void test_measurement_that_did_not_finish_is_started_anew() {
  Chip chip;
  chip.slow = true;
  Aht30Source source(chip);
  source.read();
  assertNothing(source.read());
  chip.slow = false;
  assertNothing(source.read());
  assertSample(24.02f, 30.09f, source.read());
}

void test_sensor_that_is_plugged_out_and_in_again() {
  Chip chip;
  chip.present = false;
  Aht30Source source(chip);
  assertNothing(source.read());
  assertNothing(source.read());
  chip.present = true;
  assertNothing(source.read());
  assertSample(24.02f, 30.09f, source.read());
  chip.present = false;
  assertNothing(source.read());
  chip.present = true;
  assertNothing(source.read());
  assertSample(24.02f, 30.09f, source.read());
}

void test_uncalibrated_sensor_is_calibrated_first() {
  Chip chip;
  chip.calibrated = false;
  Aht30Source source(chip);
  assertNothing(source.read());
  TEST_ASSERT_TRUE(chip.calibrated);
  TEST_ASSERT_EQUAL_INT(0, chip.measurements);
  assertNothing(source.read());
  assertSample(24.02f, 30.09f, source.read());
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_checksum_is_the_one_of_the_datasheet);
  RUN_TEST(test_every_call_takes_what_the_previous_one_asked_for);
  RUN_TEST(test_edges_of_the_scale);
  RUN_TEST(test_garbled_answer_is_not_a_temperature);
  RUN_TEST(test_measurement_that_did_not_finish_is_started_anew);
  RUN_TEST(test_sensor_that_is_plugged_out_and_in_again);
  RUN_TEST(test_uncalibrated_sensor_is_calibrated_first);
  return UNITY_END();
}
