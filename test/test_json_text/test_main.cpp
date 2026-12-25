#include <unity.h>

#include <cmath>
#include <limits>
#include <string>

#include <ArduinoJson.h>

#include "web/JsonText.h"
#include "web/TimeStatusJson.h"

namespace {

void test_escape_round_trips_every_ascii_character() {
  std::string original;
  for (int code = 1; code < 0x80; ++code) {
    original += static_cast<char>(code);
  }
  original += "Ёлка и цветы";

  const std::string json = "{\"text\":\"" + lamp::web::escapeJson(original) + "\"}";

  DynamicJsonDocument document(2048);
  TEST_ASSERT_TRUE(deserializeJson(document, json) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_STRING(original.c_str(), document["text"].as<const char*>());
}

void test_escape_writes_control_characters_as_hex() {
  TEST_ASSERT_EQUAL_STRING("a\\u001fb\\u0001", lamp::web::escapeJson("a\x1f""b\x01").c_str());
  TEST_ASSERT_EQUAL_STRING("\\n\\r\\t\\\"\\\\", lamp::web::escapeJson("\n\r\t\"\\").c_str());
}

void test_decimal_keeps_two_places_and_drops_zeros() {
  TEST_ASSERT_EQUAL_STRING("23.5", lamp::web::formatDecimal(23.5f).c_str());
  TEST_ASSERT_EQUAL_STRING("48.25", lamp::web::formatDecimal(48.25f).c_str());
  TEST_ASSERT_EQUAL_STRING("7", lamp::web::formatDecimal(7.0f).c_str());
  TEST_ASSERT_EQUAL_STRING("0.05", lamp::web::formatDecimal(0.05f).c_str());
  TEST_ASSERT_EQUAL_STRING("0", lamp::web::formatDecimal(0.0f).c_str());
  TEST_ASSERT_EQUAL_STRING("21.35", lamp::web::formatDecimal(21.3478f).c_str());
}

void test_decimal_keeps_the_sign_below_zero() {
  TEST_ASSERT_EQUAL_STRING("-0.5", lamp::web::formatDecimal(-0.5f).c_str());
  TEST_ASSERT_EQUAL_STRING("-12.07", lamp::web::formatDecimal(-12.07f).c_str());
  TEST_ASSERT_EQUAL_STRING("0", lamp::web::formatDecimal(-0.001f).c_str());
}

void test_decimal_never_writes_what_json_cannot_carry() {
  TEST_ASSERT_EQUAL_STRING(
      "null", lamp::web::formatDecimal(std::numeric_limits<float>::quiet_NaN()).c_str());
  TEST_ASSERT_EQUAL_STRING(
      "null", lamp::web::formatDecimal(std::numeric_limits<float>::infinity()).c_str());
}

void test_time_status_json_is_a_valid_object() {
  lamp::web::TimeStatusSnapshot snapshot;
  snapshot.currentTime = "12:34:56";
  snapshot.timezone = "MSK-3";
  snapshot.syncStatus = "ntp_synced";
  snapshot.ntpServer = "http://\"quoted\"";
  snapshot.epoch = 1798190000L;

  DynamicJsonDocument document(1024);
  TEST_ASSERT_TRUE(deserializeJson(document, lamp::web::buildTimeStatusJson(snapshot)) ==
                   DeserializationError::Ok);
  TEST_ASSERT_EQUAL_STRING("12:34:56", document["currentTime"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("MSK-3", document["timezone"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("ntp_synced", document["syncStatus"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("http://\"quoted\"", document["ntpServer"].as<const char*>());
  TEST_ASSERT_TRUE(document["epoch"].as<long>() == 1798190000L);
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_escape_round_trips_every_ascii_character);
  RUN_TEST(test_escape_writes_control_characters_as_hex);
  RUN_TEST(test_decimal_keeps_two_places_and_drops_zeros);
  RUN_TEST(test_decimal_keeps_the_sign_below_zero);
  RUN_TEST(test_decimal_never_writes_what_json_cannot_carry);
  RUN_TEST(test_time_status_json_is_a_valid_object);
  return UNITY_END();
}
