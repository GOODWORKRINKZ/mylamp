#include <unity.h>

#include "time/HttpDate.h"

namespace {

using lamp::time::parseHttpDate;

void assert_epoch(int64_t expected, const char* text) {
  TEST_ASSERT_TRUE_MESSAGE(parseHttpDate(text) == expected, text);
}

void test_reads_the_date_header_of_a_server() {
  assert_epoch(784111777, "Sun, 06 Nov 1994 08:49:37 GMT");  // the example of RFC 9110
  assert_epoch(1780392761, "Tue, 02 Jun 2026 09:32:41 GMT");
  assert_epoch(1767225600, "Thu, 01 Jan 2026 00:00:00 GMT");
}

void test_counts_every_month() {
  assert_epoch(1798718400, "Thu, 31 Dec 2026 12:00:00 GMT");
  assert_epoch(1769860800, "Sat, 31 Jan 2026 12:00:00 GMT");
  assert_epoch(1769947200, "Sun, 01 Feb 2026 12:00:00 GMT");
  assert_epoch(1785499200, "Fri, 31 Jul 2026 12:00:00 GMT");
  assert_epoch(1785585600, "Sat, 01 Aug 2026 12:00:00 GMT");
}

void test_knows_leap_years() {
  assert_epoch(1835481599, "Tue, 29 Feb 2028 23:59:59 GMT");
  assert_epoch(1835481600, "Wed, 01 Mar 2028 00:00:00 GMT");
  assert_epoch(951868800, "Wed, 01 Mar 2000 00:00:00 GMT");   // 2000 is a leap year
  assert_epoch(4107542400, "Mon, 01 Mar 2100 00:00:00 GMT");  // 2100 is not
  assert_epoch(0, "Mon, 29 Feb 2027 00:00:00 GMT");
}

void test_goes_past_the_year_2038() {
  assert_epoch(2147483648, "Tue, 19 Jan 2038 03:14:08 GMT");
}

void test_takes_a_leap_second() {
  assert_epoch(1798761600, "Thu, 31 Dec 2026 23:59:60 GMT");
}

void test_refuses_anything_else() {
  assert_epoch(0, nullptr);
  assert_epoch(0, "");
  assert_epoch(0, "Tue, 02 Jun 2026 09:32:41");
  assert_epoch(0, "Tue, 02 Jun 2026 09:32:41 GMT ");
  assert_epoch(0, "Tue, 02 Jun 2026 09:32:41 MSK");
  assert_epoch(0, "Tuesday, 02-Jun-26 09:32:41 GMT");
  assert_epoch(0, "Tue Jun  2 09:32:41 2026     ");
  assert_epoch(0, "Tue, 02 Foo 2026 09:32:41 GMT");
  assert_epoch(0, "Tue, 00 Jun 2026 09:32:41 GMT");
  assert_epoch(0, "Tue, 31 Jun 2026 09:32:41 GMT");
  assert_epoch(0, "Tue, 02 Jun 1969 09:32:41 GMT");
  assert_epoch(0, "Tue, 02 Jun 2026 24:32:41 GMT");
  assert_epoch(0, "Tue, 02 Jun 2026 09:60:41 GMT");
  assert_epoch(0, "Tue, 02 Jun 2026 09:32:61 GMT");
  assert_epoch(0, "Tue, 0x Jun 2026 09:32:41 GMT");
  assert_epoch(0, "Tue, 02 Jun 2x26 09:32:41 GMT");
  assert_epoch(0, "Tue, 02 Jun 2026 -9:32:41 GMT");
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_reads_the_date_header_of_a_server);
  RUN_TEST(test_counts_every_month);
  RUN_TEST(test_knows_leap_years);
  RUN_TEST(test_goes_past_the_year_2038);
  RUN_TEST(test_takes_a_leap_second);
  RUN_TEST(test_refuses_anything_else);
  return UNITY_END();
}
