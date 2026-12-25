#include <unity.h>

#include <stdint.h>

#include <string>

#include "network/WiFiSupervisor.h"

namespace {

using lamp::network::JoinProblem;
using lamp::network::NetworkMode;
using lamp::network::NetworkSettings;
using lamp::network::WiFiLink;
using lamp::network::WiFiSupervisor;

constexpr uint32_t kStepMs = 250;
constexpr uint32_t kJoinMs = 3000;

// A radio in a house with one network, which can be switched off; joining takes three seconds.
class House : public lamp::network::IWiFiAdapter {
 public:
  bool startAccessPoint(const std::string& name) override {
    ++ownNetworkStarts;
    ownNetworkUp = ownNetworkWorks;
    ownNetworkName = name;
    return ownNetworkWorks;
  }
  void stopAccessPoint() override { ownNetworkUp = false; }
  std::string accessPointAddress() const override { return "192.168.4.1"; }
  int accessPointGuests() const override { return guests; }

  void beginStation(const std::string& ssid, const std::string& password) override {
    ++attempts;
    seeking = true;
    connected = false;
    problem = JoinProblem::kNone;
    ssid_ = ssid;
    password_ = password;
    joinInMs_ = kJoinMs;
  }
  void stopStation() override {
    seeking = false;
    connected = false;
  }
  bool stationConnected() const override { return connected; }
  std::string stationAddress() const override { return address; }
  JoinProblem stationProblem() const override { return problem; }

  void live(uint32_t stepMs) {
    if (connected && !homeOnAir) {
      connected = false;  // The radio itself keeps looking for the lost network.
      joinInMs_ = kJoinMs;
    }
    if (!seeking || connected) {
      return;
    }
    if (joinInMs_ > stepMs) {
      joinInMs_ -= stepMs;
      return;
    }
    if (!homeOnAir || ssid_ != "Home") {
      problem = JoinProblem::kNetworkNotFound;
    } else if (password_ != "right password") {
      problem = JoinProblem::kPasswordRejected;
    } else {
      problem = JoinProblem::kNone;
      connected = true;
    }
  }

  bool homeOnAir = true;
  bool ownNetworkWorks = true;
  int guests = 0;
  std::string address = "192.168.1.50";

  bool ownNetworkUp = false;
  std::string ownNetworkName;
  int ownNetworkStarts = 0;
  int attempts = 0;
  bool seeking = false;
  bool connected = false;
  JoinProblem problem = JoinProblem::kNone;

 private:
  std::string ssid_;
  std::string password_;
  uint32_t joinInMs_ = 0;
};

class Lamp {
 public:
  explicit Lamp(uint32_t startedAtMs = 0) : nowMs(startedAtMs) {}

  void configure(const NetworkSettings& settings) { wifi.configure(settings, nowMs); }

  // Returns how many times the state has changed meanwhile.
  int run(uint32_t durationMs) {
    int changes = 0;
    for (uint32_t passedMs = 0; passedMs < durationMs; passedMs += kStepMs) {
      nowMs += kStepMs;
      house.live(kStepMs);
      changes += wifi.tick(nowMs) ? 1 : 0;
    }
    return changes;
  }

  WiFiLink link() const { return wifi.state().link; }

  House house;
  WiFiSupervisor wifi{house};
  uint32_t nowMs;
};

NetworkSettings homeSettings(const std::string& ssid = "Home",
                             const std::string& password = "right password") {
  NetworkSettings settings;
  settings.preferredMode = NetworkMode::kClient;
  settings.accessPointName = "MYLAMP";
  settings.clientSsid = ssid;
  settings.clientPassword = password;
  return settings;
}

NetworkSettings ownNetworkSettings(const std::string& name = "MYLAMP") {
  NetworkSettings settings = homeSettings();
  settings.preferredMode = NetworkMode::kAccessPoint;
  settings.accessPointName = name;
  return settings;
}

#define ASSERT_LINK(expected, lamp) \
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>((lamp).link()))
#define ASSERT_PROBLEM(expected, lamp) \
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), \
                        static_cast<int>((lamp).wifi.state().problem))
#define ASSERT_ADDRESS(expected, lamp) \
  TEST_ASSERT_EQUAL_STRING(expected, (lamp).wifi.state().address.c_str())

void test_own_network_when_the_settings_ask_for_it() {
  Lamp lamp;
  lamp.configure(ownNetworkSettings());
  ASSERT_LINK(WiFiLink::kAccessPoint, lamp);
  ASSERT_ADDRESS("192.168.4.1", lamp);
  TEST_ASSERT_TRUE(lamp.wifi.state().ownNetworkUp);

  lamp.run(10UL * 60UL * 1000UL);
  ASSERT_LINK(WiFiLink::kAccessPoint, lamp);
  TEST_ASSERT_EQUAL_INT(1, lamp.house.ownNetworkStarts);
  TEST_ASSERT_EQUAL_INT(0, lamp.house.attempts);
}

void test_own_network_when_the_home_one_has_no_name() {
  Lamp lamp;
  lamp.configure(homeSettings(""));
  lamp.run(1000);
  ASSERT_LINK(WiFiLink::kAccessPoint, lamp);
  TEST_ASSERT_TRUE(lamp.house.ownNetworkUp);
  TEST_ASSERT_EQUAL_INT(0, lamp.house.attempts);
}

void test_joins_the_home_network_without_raising_its_own() {
  Lamp lamp;
  lamp.configure(homeSettings());
  ASSERT_LINK(WiFiLink::kConnecting, lamp);
  ASSERT_ADDRESS("", lamp);

  lamp.run(kJoinMs);
  ASSERT_LINK(WiFiLink::kOnline, lamp);
  ASSERT_ADDRESS("192.168.1.50", lamp);
  TEST_ASSERT_EQUAL_INT(0, lamp.house.ownNetworkStarts);
  TEST_ASSERT_FALSE(lamp.wifi.state().ownNetworkUp);
}

void test_raises_its_own_network_when_the_home_one_is_not_there() {
  Lamp lamp;
  lamp.house.homeOnAir = false;
  lamp.configure(homeSettings());

  lamp.run(WiFiSupervisor::kAttemptMs - kStepMs);
  ASSERT_LINK(WiFiLink::kConnecting, lamp);
  TEST_ASSERT_FALSE(lamp.house.ownNetworkUp);

  lamp.run(kStepMs);
  ASSERT_LINK(WiFiLink::kFallback, lamp);
  ASSERT_PROBLEM(JoinProblem::kNetworkNotFound, lamp);
  ASSERT_ADDRESS("192.168.4.1", lamp);
  TEST_ASSERT_TRUE(lamp.house.ownNetworkUp);
  TEST_ASSERT_FALSE(lamp.house.seeking);
}

void test_says_that_the_password_was_rejected() {
  Lamp lamp;
  lamp.configure(homeSettings("Home", "wrong password"));
  lamp.run(WiFiSupervisor::kAttemptMs);
  ASSERT_LINK(WiFiLink::kFallback, lamp);
  ASSERT_PROBLEM(JoinProblem::kPasswordRejected, lamp);
}

void test_goes_home_when_the_network_returns_and_then_drops_its_own() {
  Lamp lamp;
  lamp.house.homeOnAir = false;
  lamp.configure(homeSettings());
  lamp.run(10UL * 60UL * 1000UL);
  ASSERT_LINK(WiFiLink::kFallback, lamp);

  lamp.house.homeOnAir = true;
  lamp.run(WiFiSupervisor::kRetryPauseMs + 2 * kJoinMs);
  ASSERT_LINK(WiFiLink::kOnline, lamp);
  ASSERT_PROBLEM(JoinProblem::kNone, lamp);
  ASSERT_ADDRESS("192.168.1.50", lamp);
  TEST_ASSERT_TRUE(lamp.house.ownNetworkUp);

  lamp.run(WiFiSupervisor::kFarewellMs);
  ASSERT_LINK(WiFiLink::kOnline, lamp);
  TEST_ASSERT_FALSE(lamp.house.ownNetworkUp);
  TEST_ASSERT_FALSE(lamp.wifi.state().ownNetworkUp);
}

void test_looks_for_home_less_often_while_somebody_uses_its_own_network() {
  Lamp lamp;
  lamp.house.homeOnAir = false;
  lamp.house.guests = 1;
  lamp.configure(homeSettings());
  lamp.run(WiFiSupervisor::kAttemptMs);
  TEST_ASSERT_EQUAL_INT(1, lamp.house.attempts);

  lamp.run(WiFiSupervisor::kRetryPauseWithGuestsMs - kStepMs);
  TEST_ASSERT_EQUAL_INT(1, lamp.house.attempts);
  lamp.run(kStepMs);
  TEST_ASSERT_EQUAL_INT(2, lamp.house.attempts);

  // The guest has left: back to the short pause, counted from the end of the last attempt.
  lamp.house.guests = 0;
  lamp.run(kJoinMs + WiFiSupervisor::kRetryPauseMs);
  TEST_ASSERT_EQUAL_INT(3, lamp.house.attempts);
}

void test_a_retry_ends_as_soon_as_the_reason_is_known() {
  Lamp lamp;
  lamp.house.homeOnAir = false;
  lamp.configure(homeSettings());
  lamp.run(WiFiSupervisor::kAttemptMs + WiFiSupervisor::kRetryPauseMs);
  TEST_ASSERT_EQUAL_INT(2, lamp.house.attempts);
  TEST_ASSERT_TRUE(lamp.house.seeking);
  lamp.run(kJoinMs);
  TEST_ASSERT_FALSE(lamp.house.seeking);
  ASSERT_LINK(WiFiLink::kFallback, lamp);
}

void test_waits_out_a_restart_of_the_router() {
  Lamp lamp;
  lamp.configure(homeSettings());
  lamp.run(60UL * 1000UL);

  lamp.house.homeOnAir = false;
  lamp.run(90UL * 1000UL);
  ASSERT_LINK(WiFiLink::kConnecting, lamp);
  ASSERT_ADDRESS("", lamp);
  TEST_ASSERT_EQUAL_INT(0, lamp.house.ownNetworkStarts);

  lamp.house.homeOnAir = true;
  lamp.run(kJoinMs + kStepMs);
  ASSERT_LINK(WiFiLink::kOnline, lamp);
  ASSERT_PROBLEM(JoinProblem::kNone, lamp);
}

void test_raises_its_own_network_when_the_home_one_is_gone_for_long() {
  Lamp lamp;
  lamp.configure(homeSettings());
  lamp.run(60UL * 1000UL);

  lamp.house.homeOnAir = false;
  lamp.run(WiFiSupervisor::kOutagePatienceMs);
  ASSERT_LINK(WiFiLink::kConnecting, lamp);
  lamp.run(kStepMs);
  ASSERT_LINK(WiFiLink::kFallback, lamp);
  TEST_ASSERT_TRUE(lamp.house.ownNetworkUp);
}

void test_keeps_its_own_network_while_a_guest_sets_up_the_home_one() {
  Lamp lamp;
  lamp.house.guests = 1;
  lamp.configure(ownNetworkSettings());
  lamp.run(60UL * 1000UL);

  lamp.configure(homeSettings());
  ASSERT_LINK(WiFiLink::kConnecting, lamp);
  ASSERT_ADDRESS("192.168.4.1", lamp);

  lamp.run(kJoinMs);
  ASSERT_LINK(WiFiLink::kOnline, lamp);
  ASSERT_ADDRESS("192.168.1.50", lamp);
  TEST_ASSERT_TRUE(lamp.house.ownNetworkUp);
  TEST_ASSERT_EQUAL_INT(1, lamp.house.ownNetworkStarts);
}

void test_a_guest_corrects_a_wrong_password_without_losing_the_lamp() {
  Lamp lamp;
  lamp.house.guests = 1;
  lamp.configure(ownNetworkSettings());
  lamp.configure(homeSettings("Home", "wrong password"));
  lamp.run(WiFiSupervisor::kAttemptMs);
  ASSERT_LINK(WiFiLink::kFallback, lamp);
  ASSERT_PROBLEM(JoinProblem::kPasswordRejected, lamp);
  TEST_ASSERT_EQUAL_INT(1, lamp.house.ownNetworkStarts);

  lamp.configure(homeSettings());
  ASSERT_LINK(WiFiLink::kConnecting, lamp);
  ASSERT_PROBLEM(JoinProblem::kNone, lamp);
  lamp.run(kJoinMs);
  ASSERT_LINK(WiFiLink::kOnline, lamp);
  TEST_ASSERT_EQUAL_INT(1, lamp.house.ownNetworkStarts);
}

void test_the_same_settings_again_leave_a_working_connection_alone() {
  Lamp lamp;
  lamp.configure(homeSettings());
  lamp.run(kJoinMs);
  lamp.configure(homeSettings());
  ASSERT_LINK(WiFiLink::kOnline, lamp);
  TEST_ASSERT_EQUAL_INT(1, lamp.house.attempts);
}

void test_the_same_settings_again_mean_try_once_more() {
  Lamp lamp;
  lamp.house.guests = 1;
  lamp.house.homeOnAir = false;
  lamp.configure(homeSettings());
  lamp.run(WiFiSupervisor::kAttemptMs + 1000);
  ASSERT_LINK(WiFiLink::kFallback, lamp);

  lamp.house.homeOnAir = true;
  lamp.configure(homeSettings());
  lamp.run(kJoinMs);
  ASSERT_LINK(WiFiLink::kOnline, lamp);
}

void test_back_to_its_own_network_for_good() {
  Lamp lamp;
  lamp.configure(homeSettings());
  lamp.run(5UL * 60UL * 1000UL);
  TEST_ASSERT_FALSE(lamp.house.ownNetworkUp);

  lamp.configure(ownNetworkSettings());
  ASSERT_LINK(WiFiLink::kAccessPoint, lamp);
  ASSERT_ADDRESS("192.168.4.1", lamp);
  TEST_ASSERT_TRUE(lamp.house.ownNetworkUp);
  TEST_ASSERT_FALSE(lamp.house.connected);

  lamp.run(10UL * 60UL * 1000UL);
  TEST_ASSERT_EQUAL_INT(1, lamp.house.attempts);
  ASSERT_LINK(WiFiLink::kAccessPoint, lamp);
}

void test_renames_the_network_that_is_on_the_air() {
  Lamp lamp;
  lamp.configure(ownNetworkSettings("MYLAMP"));
  lamp.configure(ownNetworkSettings("KITCHEN"));
  TEST_ASSERT_EQUAL_STRING("KITCHEN", lamp.house.ownNetworkName.c_str());
  lamp.configure(ownNetworkSettings("KITCHEN"));
  TEST_ASSERT_EQUAL_INT(2, lamp.house.ownNetworkStarts);
}

void test_tries_again_when_its_own_network_does_not_come_up() {
  Lamp lamp;
  lamp.house.ownNetworkWorks = false;
  lamp.configure(ownNetworkSettings());
  TEST_ASSERT_FALSE(lamp.wifi.state().ownNetworkUp);
  ASSERT_ADDRESS("", lamp);

  lamp.house.ownNetworkWorks = true;
  lamp.run(WiFiSupervisor::kOwnNetworkRetryMs);
  TEST_ASSERT_TRUE(lamp.wifi.state().ownNetworkUp);
  ASSERT_ADDRESS("192.168.4.1", lamp);
}

void test_reports_every_change_once() {
  Lamp lamp;
  lamp.configure(homeSettings());
  TEST_ASSERT_EQUAL_INT(1, lamp.run(kStepMs));    // connecting
  TEST_ASSERT_EQUAL_INT(1, lamp.run(kJoinMs));    // online
  TEST_ASSERT_EQUAL_INT(0, lamp.run(60 * 1000));  // nothing new
  lamp.house.address = "192.168.1.77";
  TEST_ASSERT_EQUAL_INT(1, lamp.run(1000));
  ASSERT_ADDRESS("192.168.1.77", lamp);
}

void test_the_clock_of_the_lamp_may_wrap_around() {
  Lamp lamp(UINT32_MAX - 10UL * 1000UL);
  lamp.house.homeOnAir = false;
  lamp.configure(homeSettings());
  lamp.run(WiFiSupervisor::kAttemptMs - kStepMs);
  ASSERT_LINK(WiFiLink::kConnecting, lamp);
  lamp.run(kStepMs);
  ASSERT_LINK(WiFiLink::kFallback, lamp);
  lamp.run(WiFiSupervisor::kRetryPauseMs);
  TEST_ASSERT_EQUAL_INT(2, lamp.house.attempts);
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_own_network_when_the_settings_ask_for_it);
  RUN_TEST(test_own_network_when_the_home_one_has_no_name);
  RUN_TEST(test_joins_the_home_network_without_raising_its_own);
  RUN_TEST(test_raises_its_own_network_when_the_home_one_is_not_there);
  RUN_TEST(test_says_that_the_password_was_rejected);
  RUN_TEST(test_goes_home_when_the_network_returns_and_then_drops_its_own);
  RUN_TEST(test_looks_for_home_less_often_while_somebody_uses_its_own_network);
  RUN_TEST(test_a_retry_ends_as_soon_as_the_reason_is_known);
  RUN_TEST(test_waits_out_a_restart_of_the_router);
  RUN_TEST(test_raises_its_own_network_when_the_home_one_is_gone_for_long);
  RUN_TEST(test_keeps_its_own_network_while_a_guest_sets_up_the_home_one);
  RUN_TEST(test_a_guest_corrects_a_wrong_password_without_losing_the_lamp);
  RUN_TEST(test_the_same_settings_again_leave_a_working_connection_alone);
  RUN_TEST(test_the_same_settings_again_mean_try_once_more);
  RUN_TEST(test_back_to_its_own_network_for_good);
  RUN_TEST(test_renames_the_network_that_is_on_the_air);
  RUN_TEST(test_tries_again_when_its_own_network_does_not_come_up);
  RUN_TEST(test_reports_every_change_once);
  RUN_TEST(test_the_clock_of_the_lamp_may_wrap_around);
  return UNITY_END();
}
