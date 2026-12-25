#include <unity.h>

#include <string>

#include "time/LampClock.h"

namespace {

using lamp::time::ClockCheck;
using lamp::time::LampClock;

constexpr uint32_t kMinuteMs = 60UL * 1000UL;
constexpr int64_t kMorning = 1798190100;  // 2026-12-25 09:15:00 UTC

class FakeTimeSource final : public lamp::time::ITimeSource {
 public:
  int questions = 0;

  void ask() override { ++questions; }

  bool takeAnswer(int64_t& epoch) override {
    if (!answered_) {
      return false;
    }
    answered_ = false;
    epoch = answer_;
    return true;
  }

  void answer(int64_t epoch) {
    answered_ = true;
    answer_ = epoch;
  }

  void failToAnswer() { answer(0); }

 private:
  bool answered_ = false;
  int64_t answer_ = 0;
};

class FakeSystemClock final : public lamp::time::ISystemClock {
 public:
  int64_t epoch = 12;  // the chip counts from 1970 after a power-on
  int corrections = 0;

  int64_t now() const override { return epoch; }

  void set(int64_t value) override {
    epoch = value;
    ++corrections;
  }
};

struct Lamp {
  FakeTimeSource source;
  FakeSystemClock chip;
  LampClock clock{source, chip};

  Lamp() { clock.setTimezone("MSK-3"); }

  // Asks at `nowMs` and gets the right time at the same moment.
  void synchronize(uint32_t nowMs) {
    clock.tick(nowMs, true);
    source.answer(kMorning);
    clock.tick(nowMs, true);
  }
};

void assert_check(ClockCheck expected, const LampClock& clock) {
  TEST_ASSERT_EQUAL_STRING(lamp::time::clockCheckToString(expected),
                           lamp::time::clockCheckToString(clock.check()));
}

void test_states_have_the_names_the_page_knows() {
  using lamp::time::clockCheckToString;
  TEST_ASSERT_EQUAL_STRING("offline", clockCheckToString(ClockCheck::kOffline));
  TEST_ASSERT_EQUAL_STRING("asking", clockCheckToString(ClockCheck::kAsking));
  TEST_ASSERT_EQUAL_STRING("synced", clockCheckToString(ClockCheck::kSynced));
  TEST_ASSERT_EQUAL_STRING("no-answer", clockCheckToString(ClockCheck::kNoAnswer));
}

void test_nobody_is_asked_without_a_network() {
  Lamp lamp;
  for (uint32_t nowMs = 0; nowMs < 200 * kMinuteMs; nowMs += kMinuteMs) {
    lamp.clock.tick(nowMs, false);
  }

  TEST_ASSERT_EQUAL_INT(0, lamp.source.questions);
  assert_check(ClockCheck::kOffline, lamp.clock);
  TEST_ASSERT_EQUAL_STRING("", lamp.clock.text().c_str());
  TEST_ASSERT_TRUE(lamp.clock.now() == 0);
}

void test_the_first_answer_starts_the_clock() {
  Lamp lamp;
  TEST_ASSERT_TRUE(lamp.clock.tick(5000, true));
  TEST_ASSERT_EQUAL_INT(1, lamp.source.questions);
  assert_check(ClockCheck::kAsking, lamp.clock);
  TEST_ASSERT_EQUAL_STRING("", lamp.clock.text().c_str());

  lamp.source.answer(kMorning);
  TEST_ASSERT_TRUE(lamp.clock.tick(5100, true));

  assert_check(ClockCheck::kSynced, lamp.clock);
  TEST_ASSERT_EQUAL_STRING("12:15:00", lamp.clock.text().c_str());
  TEST_ASSERT_TRUE(lamp.clock.now() == kMorning);
  TEST_ASSERT_TRUE(lamp.clock.checkedAt() == kMorning);
}

void test_a_question_is_asked_once() {
  Lamp lamp;
  for (uint32_t nowMs = 0; nowMs < 200 * kMinuteMs; nowMs += kMinuteMs) {
    lamp.clock.tick(nowMs, true);
  }
  TEST_ASSERT_EQUAL_INT(1, lamp.source.questions);
}

void test_the_clock_is_checked_every_hour() {
  Lamp lamp;
  lamp.synchronize(1000);

  lamp.clock.tick(1000 + LampClock::kCheckIntervalMs - 1, true);
  TEST_ASSERT_EQUAL_INT(1, lamp.source.questions);

  lamp.clock.tick(1000 + LampClock::kCheckIntervalMs, true);
  TEST_ASSERT_EQUAL_INT(2, lamp.source.questions);
  assert_check(ClockCheck::kSynced, lamp.clock);  // the old answer still counts
}

void test_silence_is_asked_again_ever_less_often() {
  Lamp lamp;
  uint32_t nowMs = 0;
  lamp.clock.tick(nowMs, true);

  constexpr uint32_t kPausesInMinutes[] = {1, 2, 4, 8, 16, 30};
  int questions = 1;
  for (int failure = 0; failure < 100; ++failure) {  // two days of silence
    const uint32_t pauseMinutes = kPausesInMinutes[failure < 5 ? failure : 5];
    lamp.source.failToAnswer();
    lamp.clock.tick(nowMs, true);
    assert_check(ClockCheck::kNoAnswer, lamp.clock);

    lamp.clock.tick(nowMs + pauseMinutes * kMinuteMs - 1, true);
    TEST_ASSERT_EQUAL_INT(questions, lamp.source.questions);

    nowMs += pauseMinutes * kMinuteMs;
    lamp.clock.tick(nowMs, true);
    ++questions;
    TEST_ASSERT_EQUAL_INT(questions, lamp.source.questions);
  }

  // One answer brings the usual interval back.
  lamp.source.answer(kMorning);
  lamp.clock.tick(nowMs, true);
  assert_check(ClockCheck::kSynced, lamp.clock);
  lamp.clock.tick(nowMs + LampClock::kCheckIntervalMs - 1, true);
  TEST_ASSERT_EQUAL_INT(questions, lamp.source.questions);
}

void test_a_network_that_came_back_is_asked_at_once_after_a_failure() {
  Lamp lamp;
  lamp.clock.tick(0, true);
  lamp.source.failToAnswer();
  lamp.clock.tick(100, true);

  lamp.clock.tick(200, false);
  lamp.clock.tick(300, true);
  TEST_ASSERT_EQUAL_INT(2, lamp.source.questions);
}

void test_a_network_that_came_back_changes_nothing_after_an_answer() {
  Lamp lamp;
  lamp.synchronize(0);

  lamp.clock.tick(200, false);
  lamp.clock.tick(300, true);
  TEST_ASSERT_EQUAL_INT(1, lamp.source.questions);
}

void test_an_answer_that_comes_after_the_network_is_gone_counts() {
  Lamp lamp;
  lamp.clock.tick(0, true);
  lamp.source.answer(kMorning);
  lamp.clock.tick(100, false);

  assert_check(ClockCheck::kOffline, lamp.clock);
  TEST_ASSERT_EQUAL_STRING("12:15:00", lamp.clock.text().c_str());
}

void test_the_clock_runs_on_without_a_network() {
  Lamp lamp;
  lamp.synchronize(0);

  lamp.chip.epoch += 3601;
  lamp.clock.tick(3601000, false);

  TEST_ASSERT_EQUAL_STRING("13:15:01", lamp.clock.text().c_str());
  assert_check(ClockCheck::kOffline, lamp.clock);
  TEST_ASSERT_TRUE(lamp.clock.checkedAt() == kMorning);
}

void test_silence_does_not_move_the_clock() {
  Lamp lamp;
  lamp.synchronize(0);
  lamp.chip.epoch += 3600;
  lamp.clock.tick(LampClock::kCheckIntervalMs, true);

  lamp.source.failToAnswer();
  lamp.chip.epoch += 10;
  lamp.clock.tick(LampClock::kCheckIntervalMs + 10000, true);

  assert_check(ClockCheck::kNoAnswer, lamp.clock);
  TEST_ASSERT_EQUAL_STRING("13:15:10", lamp.clock.text().c_str());
  TEST_ASSERT_TRUE(lamp.clock.checkedAt() == kMorning);
  TEST_ASSERT_EQUAL_INT(1, lamp.chip.corrections);
}

void test_the_clock_is_corrected_only_when_it_is_off_by_more_than_a_second() {
  Lamp lamp;
  lamp.synchronize(0);
  TEST_ASSERT_EQUAL_INT(1, lamp.chip.corrections);

  uint32_t nowMs = 0;
  int corrections = 1;
  for (const int drift : {1, -1, 2, -2}) {
    lamp.chip.epoch = kMorning;
    nowMs += LampClock::kCheckIntervalMs;
    lamp.clock.tick(nowMs, true);
    lamp.source.answer(kMorning + drift);
    lamp.clock.tick(nowMs, true);

    const bool noticeable = drift > 1 || drift < -1;
    corrections += noticeable ? 1 : 0;
    TEST_ASSERT_EQUAL_INT(corrections, lamp.chip.corrections);
    TEST_ASSERT_TRUE(lamp.clock.now() == (noticeable ? kMorning + drift : kMorning));
  }
}

void test_a_new_timezone_is_shown_at_once() {
  Lamp lamp;
  lamp.synchronize(0);

  lamp.clock.setTimezone("VLAT-10");

  TEST_ASSERT_EQUAL_STRING("19:15:00", lamp.clock.text().c_str());
  TEST_ASSERT_EQUAL_INT(1, lamp.source.questions);
}

void test_a_date_from_the_past_is_not_an_answer() {
  Lamp lamp;
  lamp.clock.tick(0, true);
  lamp.source.answer(LampClock::kEarliestTime - 1);
  lamp.clock.tick(100, true);

  assert_check(ClockCheck::kNoAnswer, lamp.clock);
  TEST_ASSERT_EQUAL_STRING("", lamp.clock.text().c_str());
  TEST_ASSERT_EQUAL_INT(0, lamp.chip.corrections);
}

void test_the_time_survives_a_restart_of_the_program() {
  Lamp lamp;
  lamp.chip.epoch = kMorning;  // the clock of the chip goes on through a restart
  lamp.clock.tick(0, false);
  TEST_ASSERT_EQUAL_STRING("12:15:00", lamp.clock.text().c_str());

  lamp.clock.tick(100, true);
  assert_check(ClockCheck::kAsking, lamp.clock);
  TEST_ASSERT_EQUAL_STRING("12:15:00", lamp.clock.text().c_str());
  TEST_ASSERT_TRUE(lamp.clock.checkedAt() == 0);
}

void test_tick_reports_a_change_of_state_and_nothing_else() {
  Lamp lamp;
  TEST_ASSERT_FALSE(lamp.clock.tick(0, false));
  TEST_ASSERT_TRUE(lamp.clock.tick(100, true));
  TEST_ASSERT_FALSE(lamp.clock.tick(200, true));

  lamp.source.answer(kMorning);
  TEST_ASSERT_TRUE(lamp.clock.tick(300, true));
  lamp.chip.epoch += 1;
  TEST_ASSERT_FALSE(lamp.clock.tick(1300, true));

  TEST_ASSERT_TRUE(lamp.clock.tick(1400, false));
  TEST_ASSERT_TRUE(lamp.clock.tick(1500, true));
}

void test_the_hour_is_counted_through_the_wrap_of_millis() {
  Lamp lamp;
  const uint32_t beforeWrap = 0xFFFFFFFFUL - kMinuteMs;
  lamp.synchronize(beforeWrap);

  lamp.clock.tick(beforeWrap + LampClock::kCheckIntervalMs - 1, true);
  TEST_ASSERT_EQUAL_INT(1, lamp.source.questions);
  lamp.clock.tick(beforeWrap + LampClock::kCheckIntervalMs, true);
  TEST_ASSERT_EQUAL_INT(2, lamp.source.questions);
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_states_have_the_names_the_page_knows);
  RUN_TEST(test_nobody_is_asked_without_a_network);
  RUN_TEST(test_the_first_answer_starts_the_clock);
  RUN_TEST(test_a_question_is_asked_once);
  RUN_TEST(test_the_clock_is_checked_every_hour);
  RUN_TEST(test_silence_is_asked_again_ever_less_often);
  RUN_TEST(test_a_network_that_came_back_is_asked_at_once_after_a_failure);
  RUN_TEST(test_a_network_that_came_back_changes_nothing_after_an_answer);
  RUN_TEST(test_an_answer_that_comes_after_the_network_is_gone_counts);
  RUN_TEST(test_the_clock_runs_on_without_a_network);
  RUN_TEST(test_silence_does_not_move_the_clock);
  RUN_TEST(test_the_clock_is_corrected_only_when_it_is_off_by_more_than_a_second);
  RUN_TEST(test_a_new_timezone_is_shown_at_once);
  RUN_TEST(test_a_date_from_the_past_is_not_an_answer);
  RUN_TEST(test_the_time_survives_a_restart_of_the_program);
  RUN_TEST(test_tick_reports_a_change_of_state_and_nothing_else);
  RUN_TEST(test_the_hour_is_counted_through_the_wrap_of_millis);
  return UNITY_END();
}
