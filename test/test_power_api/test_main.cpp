#include <unity.h>

#include "web/PowerApi.h"

using lamp::web::PowerRequest;
using lamp::web::parsePowerRequest;

namespace {

void expectKind(PowerRequest::Kind expected, const char* on, const char* minutes) {
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(expected),
                          static_cast<uint8_t>(parsePowerRequest(on, minutes).kind));
}

void test_on_off_and_toggle() {
  expectKind(PowerRequest::Kind::kOn, "1", "");
  expectKind(PowerRequest::Kind::kOn, "true", "");
  expectKind(PowerRequest::Kind::kOff, "0", "");
  expectKind(PowerRequest::Kind::kOff, "false", "");
  expectKind(PowerRequest::Kind::kToggle, "toggle", "");
}

void test_the_timer_counts_in_minutes_up_to_twelve_hours() {
  TEST_ASSERT_EQUAL_UINT32(45, parsePowerRequest("", "45").minutes);
  expectKind(PowerRequest::Kind::kOffIn, "", "0");
  expectKind(PowerRequest::Kind::kOffIn, "1", "720");
  expectKind(PowerRequest::Kind::kInvalid, "", "721");
}

void test_nonsense_changes_nothing() {
  for (const char* on : {"", "yes", "2", " 1"}) {
    expectKind(PowerRequest::Kind::kInvalid, on, "");
  }
  for (const char* minutes : {"-5", "5m", "1.5", "99999999999999999999"}) {
    expectKind(PowerRequest::Kind::kInvalid, "1", minutes);
  }
}

void test_the_answer_says_whether_it_shines_and_for_how_long() {
  lamp::web::PowerStatus status;
  TEST_ASSERT_EQUAL_STRING("{\"on\":true,\"offInSeconds\":0}", buildPowerJson(status).c_str());
  status.offInSeconds = 1800;
  TEST_ASSERT_EQUAL_STRING("{\"on\":true,\"offInSeconds\":1800}", buildPowerJson(status).c_str());
  status = {false, 0};
  TEST_ASSERT_EQUAL_STRING("{\"on\":false,\"offInSeconds\":0}", buildPowerJson(status).c_str());
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_on_off_and_toggle);
  RUN_TEST(test_the_timer_counts_in_minutes_up_to_twelve_hours);
  RUN_TEST(test_nonsense_changes_nothing);
  RUN_TEST(test_the_answer_says_whether_it_shines_and_for_how_long);
  return UNITY_END();
}
