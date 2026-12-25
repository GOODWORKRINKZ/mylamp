#include <unity.h>

#include "time/LocalTime.h"

namespace {

using lamp::time::formatLocalTime;
using lamp::time::isKnownTimezone;
using lamp::time::useTimezone;

constexpr const char* kCentralEurope = "CET-1CEST,M3.5.0,M10.5.0/3";
constexpr const char* kEasternEurope = "EET-2EEST,M3.5.0/3,M10.5.0/4";
constexpr const char* kNewYork = "EST5EDT,M3.2.0/2,M11.1.0/2";
constexpr const char* kLosAngeles = "PST8PDT,M3.2.0/2,M11.1.0/2";

constexpr int64_t kWinterDay = 1798190100;  // 2026-12-25 09:15:00 UTC
constexpr int64_t kSummerDay = 1782897300;  // 2026-07-01 09:15:00 UTC

void assert_wall_clock(const char* expected, const char* timezone, int64_t epoch) {
  useTimezone(timezone);
  TEST_ASSERT_EQUAL_STRING_MESSAGE(expected, formatLocalTime(epoch).c_str(), timezone);
}

void test_russian_timezones_are_the_same_all_year_round() {
  struct Case {
    const char* timezone;
    const char* expected;
  };
  const Case cases[] = {
      {"UTC0", "09:15:00"},    {"EET-2", "11:15:00"},   {"MSK-3", "12:15:00"},
      {"SAMT-4", "13:15:00"},  {"YEKT-5", "14:15:00"},  {"OMST-6", "15:15:00"},
      {"KRAT-7", "16:15:00"},  {"IRKT-8", "17:15:00"},  {"YAKT-9", "18:15:00"},
      {"VLAT-10", "19:15:00"}, {"MAGT-11", "20:15:00"}, {"PETT-12", "21:15:00"},
  };
  for (const Case& item : cases) {
    assert_wall_clock(item.expected, item.timezone, kWinterDay);
    assert_wall_clock(item.expected, item.timezone, kSummerDay);
  }
}

void test_europe_moves_its_clocks_in_march_and_october() {
  constexpr int64_t kSpring = 1774746000;  // 2026-03-29 01:00 UTC, all of Europe at once
  assert_wall_clock("01:59:59", kCentralEurope, kSpring - 1);
  assert_wall_clock("03:00:00", kCentralEurope, kSpring);
  assert_wall_clock("02:59:59", kEasternEurope, kSpring - 1);
  assert_wall_clock("04:00:00", kEasternEurope, kSpring);

  constexpr int64_t kAutumn = 1792890000;  // 2026-10-25 01:00 UTC
  assert_wall_clock("02:59:59", kCentralEurope, kAutumn - 1);
  assert_wall_clock("02:00:00", kCentralEurope, kAutumn);
  assert_wall_clock("03:59:59", kEasternEurope, kAutumn - 1);
  assert_wall_clock("03:00:00", kEasternEurope, kAutumn);
}

void test_america_moves_its_clocks_in_march_and_november() {
  constexpr int64_t kNewYorkSpring = 1772953200;  // 2026-03-08 07:00 UTC
  assert_wall_clock("01:59:59", kNewYork, kNewYorkSpring - 1);
  assert_wall_clock("03:00:00", kNewYork, kNewYorkSpring);
  constexpr int64_t kLosAngelesSpring = 1772964000;  // 2026-03-08 10:00 UTC
  assert_wall_clock("01:59:59", kLosAngeles, kLosAngelesSpring - 1);
  assert_wall_clock("03:00:00", kLosAngeles, kLosAngelesSpring);

  constexpr int64_t kNewYorkAutumn = 1793512800;  // 2026-11-01 06:00 UTC
  assert_wall_clock("01:59:59", kNewYork, kNewYorkAutumn - 1);
  assert_wall_clock("01:00:00", kNewYork, kNewYorkAutumn);
  constexpr int64_t kLosAngelesAutumn = 1793523600;  // 2026-11-01 09:00 UTC
  assert_wall_clock("01:59:59", kLosAngeles, kLosAngelesAutumn - 1);
  assert_wall_clock("01:00:00", kLosAngeles, kLosAngelesAutumn);
}

void test_midnight_is_zero_hours() {
  assert_wall_clock("00:00:00", "MSK-3", 1767214800);  // 2025-12-31 21:00:00 UTC
  assert_wall_clock("23:59:59", "MSK-3", 1767214799);
}

void test_knows_the_timezones_the_page_offers_and_no_others() {
  for (const char* rule : {"UTC0", "MSK-3", "PETT-12", kCentralEurope, kEasternEurope, kNewYork,
                           kLosAngeles}) {
    TEST_ASSERT_TRUE_MESSAGE(isKnownTimezone(rule), rule);
  }
  for (const char* rule : {"", "MSK", "MSK-3 ", "msk-3", "Europe/Moscow", "CET-1CEST"}) {
    TEST_ASSERT_FALSE_MESSAGE(isKnownTimezone(rule), rule);
  }
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_russian_timezones_are_the_same_all_year_round);
  RUN_TEST(test_europe_moves_its_clocks_in_march_and_october);
  RUN_TEST(test_america_moves_its_clocks_in_march_and_november);
  RUN_TEST(test_midnight_is_zero_hours);
  RUN_TEST(test_knows_the_timezones_the_page_offers_and_no_others);
  return UNITY_END();
}
