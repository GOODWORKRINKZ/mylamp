#include "sensors/ArduinoAht30SensorSource.h"

// Replaces src/sensors/ArduinoAht30SensorSource.cpp: there is nothing on the emulated I2C.

namespace lamp::sensors {

SensorSample ArduinoAht30SensorSource::read() {
  SensorSample sample;
  sample.readOk = true;
  sample.available = true;
  sample.temperatureC = 23.4f;
  sample.humidityPercent = 41.0f;
  return sample;
}

}  // namespace lamp::sensors
