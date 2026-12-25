#include "sensors/Aht30Source.h"

namespace lamp::sensors {

namespace {

constexpr uint8_t kAddress = 0x38;
constexpr uint8_t kMeasure[] = {0xAC, 0x33, 0x00};
// Only an AHT20 may ask for it; an AHT30 comes calibrated.
constexpr uint8_t kCalibrate[] = {0xBE, 0x08, 0x00};
constexpr uint8_t kBusy = 1U << 7;
constexpr uint8_t kCalibrated = 1U << 3;

// Status, 20 bits of humidity, 20 bits of temperature, checksum.
constexpr size_t kResultLength = 7;
constexpr float kFullScale = 1048576.0f;  // 2^20

}  // namespace

uint8_t aht30Checksum(const uint8_t* bytes, size_t count) {
  uint8_t checksum = 0xFF;
  for (size_t index = 0; index < count; ++index) {
    checksum ^= bytes[index];
    for (int bit = 0; bit < 8; ++bit) {
      const bool carry = (checksum & 0x80) != 0;
      checksum = static_cast<uint8_t>(checksum << 1);
      if (carry) {
        checksum ^= 0x31;
      }
    }
  }
  return checksum;
}

Aht30Source::Aht30Source(II2cBus& bus) : bus_(bus) {}

SensorSample Aht30Source::read() {
  const SensorSample sample = measuring_ ? takeResult() : SensorSample();
  measuring_ = startMeasuring();
  return sample;
}

SensorSample Aht30Source::takeResult() {
  uint8_t result[kResultLength] = {};
  if (!bus_.read(kAddress, result, kResultLength) || (result[0] & kBusy) != 0 ||
      aht30Checksum(result, kResultLength - 1) != result[kResultLength - 1]) {
    return {};
  }

  const uint32_t humidity = (static_cast<uint32_t>(result[1]) << 12) |
                            (static_cast<uint32_t>(result[2]) << 4) | (result[3] >> 4);
  const uint32_t temperature = (static_cast<uint32_t>(result[3] & 0x0F) << 16) |
                               (static_cast<uint32_t>(result[4]) << 8) | result[5];
  SensorSample sample;
  sample.readOk = true;
  sample.available = true;
  sample.humidityPercent = static_cast<float>(humidity) * 100.0f / kFullScale;
  sample.temperatureC = static_cast<float>(temperature) * 200.0f / kFullScale - 50.0f;
  return sample;
}

bool Aht30Source::startMeasuring() {
  uint8_t status = 0;
  if (!bus_.read(kAddress, &status, 1)) {
    return false;
  }
  if ((status & kCalibrated) == 0) {
    bus_.write(kAddress, kCalibrate, sizeof(kCalibrate));
    return false;
  }
  return bus_.write(kAddress, kMeasure, sizeof(kMeasure));
}

}  // namespace lamp::sensors
