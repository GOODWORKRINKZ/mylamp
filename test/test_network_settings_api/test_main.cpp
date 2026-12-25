#include <unity.h>

#include <string>

#include <ArduinoJson.h>

#include "settings/AppSettings.h"
#include "web/NetworkSettingsJson.h"

namespace {

using lamp::network::NetworkMode;
using lamp::settings::AppSettings;

AppSettings makeHomeSettings() {
  AppSettings settings;
  settings.network.preferredMode = NetworkMode::kClient;
  settings.network.accessPointName = "MYLAMP-ROOM";
  settings.network.clientSsid = "HomeWiFi";
  settings.network.clientPassword = "old password";
  return settings;
}

std::string update(AppSettings& settings, const std::string& mode, const std::string& ownName,
                   const std::string& ssid, const std::string& password) {
  std::string error;
  const bool applied =
      lamp::web::applyNetworkSettingsUpdate(mode, ownName, ssid, password, settings, error);
  TEST_ASSERT_EQUAL(applied, error.empty());
  return error;
}

void assertMode(NetworkMode expected, const AppSettings& settings) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected),
                        static_cast<int>(settings.network.preferredMode));
}

void test_json_shows_the_settings_but_not_the_password() {
  const std::string json = lamp::web::buildNetworkSettingsJson(makeHomeSettings());

  DynamicJsonDocument document(1024);
  TEST_ASSERT_TRUE(deserializeJson(document, json) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_STRING("client", document["mode"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("MYLAMP-ROOM", document["accessPointName"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("HomeWiFi", document["clientSsid"].as<const char*>());
  TEST_ASSERT_TRUE(document["clientPasswordSaved"].as<bool>());
  TEST_ASSERT_TRUE(json.find("old password") == std::string::npos);
}

void test_json_says_when_no_password_is_saved() {
  DynamicJsonDocument document(1024);
  TEST_ASSERT_TRUE(deserializeJson(document, lamp::web::buildNetworkSettingsJson(AppSettings())) ==
                   DeserializationError::Ok);
  TEST_ASSERT_FALSE(document["clientPasswordSaved"].as<bool>());
}

void test_update_takes_over_a_home_network() {
  AppSettings settings;
  TEST_ASSERT_EQUAL_STRING(
      "", update(settings, "client", "MYLAMP-ROOM", "HomeWiFi", "new password").c_str());
  assertMode(NetworkMode::kClient, settings);
  TEST_ASSERT_EQUAL_STRING("MYLAMP-ROOM", settings.network.accessPointName.c_str());
  TEST_ASSERT_EQUAL_STRING("HomeWiFi", settings.network.clientSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("new password", settings.network.clientPassword.c_str());
}

void test_empty_password_keeps_the_saved_one_for_the_same_network() {
  AppSettings settings = makeHomeSettings();
  update(settings, "client", "MYLAMP", "HomeWiFi", "");
  TEST_ASSERT_EQUAL_STRING("old password", settings.network.clientPassword.c_str());

  update(settings, "client", "MYLAMP", "HomeWiFi", "new password");
  TEST_ASSERT_EQUAL_STRING("new password", settings.network.clientPassword.c_str());
}

void test_empty_password_means_an_open_network_for_another_name() {
  AppSettings settings = makeHomeSettings();
  update(settings, "client", "MYLAMP", "Cafe", "");
  TEST_ASSERT_EQUAL_STRING("Cafe", settings.network.clientSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("", settings.network.clientPassword.c_str());
}

void test_own_network_remembers_the_way_home() {
  AppSettings settings = makeHomeSettings();
  update(settings, "ap", "", "", "");
  assertMode(NetworkMode::kAccessPoint, settings);
  TEST_ASSERT_EQUAL_STRING("MYLAMP", settings.network.accessPointName.c_str());
  TEST_ASSERT_EQUAL_STRING("HomeWiFi", settings.network.clientSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("old password", settings.network.clientPassword.c_str());
}

void test_a_refused_update_changes_nothing() {
  const std::string longName(33, 'n');
  const std::string longPassword(65, 'p');
  struct Case {
    const char* error;
    std::string mode;
    std::string ownName;
    std::string ssid;
    std::string password;
  };
  const Case cases[] = {
      {"invalid-mode", "invalid", "MYLAMP", "Other", "new password"},
      {"network-name-required", "client", "MYLAMP", "", "new password"},
      {"network-name-too-long", "client", "MYLAMP", longName, "new password"},
      {"network-name-too-long", "client", longName, "Other", "new password"},
      {"network-name-too-long", "ap", longName, "", ""},
      {"password-too-short", "client", "MYLAMP", "Other", "seven77"},
      {"password-too-long", "client", "MYLAMP", "Other", longPassword},
  };
  for (const Case& refused : cases) {
    AppSettings settings = makeHomeSettings();
    TEST_ASSERT_EQUAL_STRING(
        refused.error,
        update(settings, refused.mode, refused.ownName, refused.ssid, refused.password).c_str());
    assertMode(NetworkMode::kClient, settings);
    TEST_ASSERT_EQUAL_STRING("MYLAMP-ROOM", settings.network.accessPointName.c_str());
    TEST_ASSERT_EQUAL_STRING("HomeWiFi", settings.network.clientSsid.c_str());
    TEST_ASSERT_EQUAL_STRING("old password", settings.network.clientPassword.c_str());
  }
}

void test_names_and_passwords_of_the_greatest_length_are_fine() {
  AppSettings settings;
  const std::string name(32, 'n');
  TEST_ASSERT_EQUAL_STRING(
      "", update(settings, "client", name, name, std::string(64, 'f')).c_str());
  TEST_ASSERT_EQUAL_STRING("", update(settings, "client", name, name, "eight888").c_str());
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_json_shows_the_settings_but_not_the_password);
  RUN_TEST(test_json_says_when_no_password_is_saved);
  RUN_TEST(test_update_takes_over_a_home_network);
  RUN_TEST(test_empty_password_keeps_the_saved_one_for_the_same_network);
  RUN_TEST(test_empty_password_means_an_open_network_for_another_name);
  RUN_TEST(test_own_network_remembers_the_way_home);
  RUN_TEST(test_a_refused_update_changes_nothing);
  RUN_TEST(test_names_and_passwords_of_the_greatest_length_are_fine);
  return UNITY_END();
}
