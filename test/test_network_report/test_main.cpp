#include <unity.h>

#include "network/NetworkReport.h"

namespace {

using lamp::network::buildNetworkReport;
using lamp::network::JoinProblem;
using lamp::network::NetworkMode;
using lamp::network::NetworkReport;
using lamp::network::NetworkSettings;
using lamp::network::WiFiLink;
using lamp::network::WiFiState;

NetworkSettings makeSettings() {
  NetworkSettings settings;
  settings.preferredMode = NetworkMode::kClient;
  settings.accessPointName = "MYLAMP";
  settings.clientSsid = "Home";
  return settings;
}

WiFiState makeState(WiFiLink link, const char* address, bool ownNetworkUp) {
  WiFiState state;
  state.link = link;
  state.address = address;
  state.ownNetworkUp = ownNetworkUp;
  return state;
}

void test_online_shows_the_address() {
  const NetworkReport report =
      buildNetworkReport(makeState(WiFiLink::kOnline, "192.168.1.50", false), makeSettings());
  TEST_ASSERT_EQUAL_STRING("client", report.mode.c_str());
  TEST_ASSERT_EQUAL_STRING("192.168.1.50", report.statusLine.c_str());
  TEST_ASSERT_EQUAL_STRING("online", report.link.c_str());
  TEST_ASSERT_EQUAL_STRING("192.168.1.50", report.address.c_str());
  TEST_ASSERT_EQUAL_STRING("Home", report.homeNetwork.c_str());
  TEST_ASSERT_EQUAL_STRING("", report.ownNetwork.c_str());
  TEST_ASSERT_EQUAL_STRING("", report.problem.c_str());
}

void test_connecting_names_the_network_it_is_after() {
  const NetworkReport report =
      buildNetworkReport(makeState(WiFiLink::kConnecting, "", false), makeSettings());
  TEST_ASSERT_EQUAL_STRING("client", report.mode.c_str());
  TEST_ASSERT_EQUAL_STRING("WiFi: Home", report.statusLine.c_str());
  TEST_ASSERT_EQUAL_STRING("connecting", report.link.c_str());
  TEST_ASSERT_EQUAL_STRING("", report.address.c_str());
}

void test_fallback_names_both_networks_and_the_problem() {
  WiFiState state = makeState(WiFiLink::kFallback, "192.168.4.1", true);
  state.problem = JoinProblem::kPasswordRejected;
  NetworkReport report = buildNetworkReport(state, makeSettings());
  TEST_ASSERT_EQUAL_STRING("ap", report.mode.c_str());
  TEST_ASSERT_EQUAL_STRING("AP: MYLAMP", report.statusLine.c_str());
  TEST_ASSERT_EQUAL_STRING("fallback", report.link.c_str());
  TEST_ASSERT_EQUAL_STRING("192.168.4.1", report.address.c_str());
  TEST_ASSERT_EQUAL_STRING("password-rejected", report.problem.c_str());
  TEST_ASSERT_EQUAL_STRING("Home", report.homeNetwork.c_str());
  TEST_ASSERT_EQUAL_STRING("MYLAMP", report.ownNetwork.c_str());

  state.problem = JoinProblem::kNetworkNotFound;
  report = buildNetworkReport(state, makeSettings());
  TEST_ASSERT_EQUAL_STRING("network-not-found", report.problem.c_str());
}

void test_own_network_does_not_mention_the_remembered_home_one() {
  const NetworkReport report =
      buildNetworkReport(makeState(WiFiLink::kAccessPoint, "192.168.4.1", true), makeSettings());
  TEST_ASSERT_EQUAL_STRING("ap", report.mode.c_str());
  TEST_ASSERT_EQUAL_STRING("AP: MYLAMP", report.statusLine.c_str());
  TEST_ASSERT_EQUAL_STRING("access-point", report.link.c_str());
  TEST_ASSERT_EQUAL_STRING("", report.homeNetwork.c_str());
  TEST_ASSERT_EQUAL_STRING("MYLAMP", report.ownNetwork.c_str());
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_online_shows_the_address);
  RUN_TEST(test_connecting_names_the_network_it_is_after);
  RUN_TEST(test_fallback_names_both_networks_and_the_problem);
  RUN_TEST(test_own_network_does_not_mention_the_remembered_home_one);
  return UNITY_END();
}
