#include <unity.h>

#include <string>

#include <ArduinoJson.h>

#include "web/StatusJsonBuilder.h"

namespace {

void test_status_json_contains_build_and_runtime_fields() {
  lamp::web::StatusSnapshot snapshot;
  snapshot.version = "0.1.0-dev";
  snapshot.channel = "dev";
  snapshot.board = "esp32-c3-supermini";
  snapshot.hardwareType = "c3-cylinder32x16";
  snapshot.updateChannel = "dev";
  snapshot.updateState = "idle";
  snapshot.availableVersion = "";
  snapshot.updateError = "";
  snapshot.power.offInSeconds = 90;
  snapshot.network.mode = "ap";
  snapshot.network.statusLine = "AP: MYLAMP";
  snapshot.syncStatus = "offline";
  snapshot.currentTime = "";
  snapshot.sensorStatus = "Sensor: unavailable";
  snapshot.sensorAvailable = false;
  snapshot.temperatureC = 0.0f;
  snapshot.humidityPercent = 0.0f;
  snapshot.activeEffect = "boot-solid";
  snapshot.activePresetId = "warm_waves";
  snapshot.activePresetName = "Warm Waves";
  snapshot.autoplayEnabled = true;
  snapshot.activePlaylistId = "evening";
  snapshot.liveErrorSummary = "";
  snapshot.fps = 30;
  snapshot.loopUs = 12345;
  snapshot.frameTimeMinUs = 8000;
  snapshot.frameTimeMaxUs = 32000;
  snapshot.frameTimeAvgUs = 16000;

  const std::string json = lamp::web::buildStatusJson(snapshot);

  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"version\":\"0.1.0-dev\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"channel\":\"dev\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"hardwareType\":\"c3-cylinder32x16\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"updateChannel\":\"dev\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"updateState\":\"idle\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"availableVersion\":\"\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"updateError\":\"\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"power\":{\"on\":true,\"offInSeconds\":90}")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"networkMode\":\"ap\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"syncStatus\":\"offline\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"currentTime\":\"\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"sensorStatus\":\"Sensor: unavailable\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"temperatureC\":null")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"humidityPercent\":null")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"activeEffect\":\"boot-solid\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"activePresetId\":\"warm_waves\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"activePresetName\":\"Warm Waves\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"autoplayEnabled\":true")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"activePlaylistId\":\"evening\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"liveErrorSummary\":\"\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"fps\":30")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"loopUs\":12345")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"minFrameTimeUs\":8000")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"maxFrameTimeUs\":32000")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"avgFrameTimeUs\":16000")));
}

void test_status_json_escapes_quotes_and_backslashes() {
  lamp::web::StatusSnapshot snapshot;
  snapshot.version = "0.1.0-dev";
  snapshot.channel = "dev";
  snapshot.board = "esp32-c3\\mini";
  snapshot.hardwareType = "c3-cylinder32x16";
  snapshot.updateChannel = "stable";
  snapshot.updateState = "error";
  snapshot.availableVersion = "v0.2.0";
  snapshot.updateError = "checksum \"mismatch\"";
  snapshot.network.mode = "client";
  snapshot.network.statusLine = "IP: \"192.168.1.55\"";
  snapshot.syncStatus = "synced";
  snapshot.currentTime = "12:34:56";
  snapshot.sensorStatus = "Sensor: ok";
  snapshot.sensorAvailable = true;
  snapshot.temperatureC = 23.5f;
  snapshot.temperatureOffsetC = -13.25f;
  snapshot.humidityPercent = 48.25f;
  snapshot.activeEffect = "debug-columns";
  snapshot.activePresetId = "soft_clock";
  snapshot.activePresetName = "Soft \"Clock\"";
  snapshot.autoplayEnabled = false;
  snapshot.activePlaylistId = "";
  snapshot.liveErrorSummary = "Ошибка в строке 4: hum()\\hint";

  const std::string json = lamp::web::buildStatusJson(snapshot);

  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("esp32-c3\\\\mini")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\\\"192.168.1.55\\\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"updateChannel\":\"stable\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"updateState\":\"error\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"availableVersion\":\"v0.2.0\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("checksum \\\"mismatch\\\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"currentTime\":\"12:34:56\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"temperatureC\":23.5")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"temperatureOffsetC\":-13.25")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"humidityPercent\":48.25")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"activePresetName\":\"Soft \\\"Clock\\\"\"")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("\"autoplayEnabled\":false")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(json.find("Ошибка в строке 4: hum()\\\\hint")));
}

void test_status_json_is_one_valid_object_with_health_fields() {
  lamp::web::StatusSnapshot snapshot;
  snapshot.version = "0.1.0-dev";
  snapshot.uptimeSeconds = 4000000000UL;
  snapshot.resetReason = "power-on";
  snapshot.freeHeapBytes = 158432;
  snapshot.minFreeHeapBytes = 91000;
  snapshot.largestFreeBlockBytes = 77812;
  snapshot.wifiRssiAvailable = true;
  snapshot.wifiRssiDbm = -61;

  DynamicJsonDocument document(4096);
  TEST_ASSERT_TRUE(deserializeJson(document, lamp::web::buildStatusJson(snapshot)) ==
                   DeserializationError::Ok);
  TEST_ASSERT_EQUAL_STRING("0.1.0-dev", document["version"].as<const char*>());
  TEST_ASSERT_EQUAL_UINT32(4000000000UL, document["uptimeSeconds"].as<uint32_t>());
  TEST_ASSERT_EQUAL_STRING("power-on", document["resetReason"].as<const char*>());
  TEST_ASSERT_EQUAL_UINT32(158432, document["freeHeapBytes"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(91000, document["minFreeHeapBytes"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(77812, document["largestFreeBlockBytes"].as<uint32_t>());
  TEST_ASSERT_EQUAL_INT(-61, document["wifiRssiDbm"].as<int>());
}

void test_status_json_tells_everything_about_the_network() {
  lamp::web::StatusSnapshot snapshot;
  snapshot.network.mode = "ap";
  snapshot.network.statusLine = "AP: MYLAMP";
  snapshot.network.link = "fallback";
  snapshot.network.address = "192.168.4.1";
  snapshot.network.problem = "network-not-found";
  snapshot.network.homeNetwork = "Дом \"2\"";
  snapshot.network.ownNetwork = "MYLAMP";

  DynamicJsonDocument document(4096);
  TEST_ASSERT_TRUE(deserializeJson(document, lamp::web::buildStatusJson(snapshot)) ==
                   DeserializationError::Ok);
  TEST_ASSERT_EQUAL_STRING("ap", document["networkMode"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("AP: MYLAMP", document["networkStatus"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("fallback", document["networkLink"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("192.168.4.1", document["networkAddress"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("network-not-found", document["networkProblem"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("Дом \"2\"", document["homeNetwork"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("MYLAMP", document["ownNetwork"].as<const char*>());
}

void test_status_json_has_no_signal_level_without_a_station_link() {
  DynamicJsonDocument document(4096);
  TEST_ASSERT_TRUE(deserializeJson(document,
                                   lamp::web::buildStatusJson(lamp::web::StatusSnapshot())) ==
                   DeserializationError::Ok);
  TEST_ASSERT_TRUE(document.containsKey("wifiRssiDbm"));
  TEST_ASSERT_TRUE(document["wifiRssiDbm"].isNull());
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_status_json_contains_build_and_runtime_fields);
  RUN_TEST(test_status_json_escapes_quotes_and_backslashes);
  RUN_TEST(test_status_json_is_one_valid_object_with_health_fields);
  RUN_TEST(test_status_json_tells_everything_about_the_network);
  RUN_TEST(test_status_json_has_no_signal_level_without_a_station_link);
  return UNITY_END();
}