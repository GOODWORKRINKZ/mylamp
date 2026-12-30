#include <unity.h>

#include <map>
#include <string>
#include <type_traits>
#include <utility>

#include "settings/AppSettingsPersistence.h"
#include "settings/SettingsAccess.h"

namespace {

class FakeSettingsBackend final : public lamp::settings::ISettingsBackend {
 public:
  bool ready = true;
  std::map<std::string, std::string> values;

  bool isReady() const override {
    return ready;
  }

  bool getString(const char* key, std::string& value) const override {
    const auto it = values.find(key);
    if (it == values.end()) {
      return false;
    }
    value = it->second;
    return true;
  }

  void putString(const char* key, const std::string& value) override {
    values[key] = value;
  }
};

template <typename T, typename = void>
struct has_update_channel : std::false_type {};

template <typename T>
struct has_update_channel<T, std::void_t<decltype(std::declval<T>().update.channel)>>
    : std::true_type {};

template <typename T, typename = void>
struct has_clock_timezone : std::false_type {};

template <typename T>
struct has_clock_timezone<T, std::void_t<decltype(std::declval<T>().clock.timezone)>>
  : std::true_type {};

void assert_all_keys_fit_nvs_limit(const FakeSettingsBackend& backend) {
  for (const auto& entry : backend.values) {
    const std::string& key = entry.first;
    TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(15, static_cast<uint32_t>(key.size()),
                                             key.c_str());
  }
}

void test_app_settings_exposes_update_channel() {
  TEST_ASSERT_TRUE(has_update_channel<lamp::settings::AppSettings>::value);
}

void test_app_settings_exposes_clock_timezone() {
  TEST_ASSERT_TRUE(has_clock_timezone<lamp::settings::AppSettings>::value);
}

void test_load_uses_defaults_when_storage_is_empty() {
  FakeSettingsBackend backend;
  lamp::settings::AppSettingsPersistence persistence;

  const lamp::settings::AppSettings settings = persistence.load(backend);

  TEST_ASSERT_EQUAL_INT(static_cast<int>(lamp::network::NetworkMode::kAccessPoint),
                        static_cast<int>(settings.network.preferredMode));
  TEST_ASSERT_EQUAL_STRING("MYLAMP", settings.network.accessPointName.c_str());
  TEST_ASSERT_EQUAL_STRING("UTC0", settings.clock.timezone.c_str());
  TEST_ASSERT_EQUAL_STRING("stable", settings.update.channel.c_str());
}

void test_load_reads_saved_network_clock_and_update_settings() {
  FakeSettingsBackend backend;
  backend.values["network.mode"] = "client";
  backend.values["network.apName"] = "MYLAMP-ROOM";
  backend.values["network.clSsid"] = "HomeWiFi";
  backend.values["network.clPass"] = "secret";
  backend.values["clock.timezone"] = "MSK-3";
  backend.values["update.channel"] = "dev";

  lamp::settings::AppSettingsPersistence persistence;
  const lamp::settings::AppSettings settings = persistence.load(backend);

  TEST_ASSERT_EQUAL_INT(static_cast<int>(lamp::network::NetworkMode::kClient),
                        static_cast<int>(settings.network.preferredMode));
  TEST_ASSERT_EQUAL_STRING("MYLAMP-ROOM", settings.network.accessPointName.c_str());
  TEST_ASSERT_EQUAL_STRING("HomeWiFi", settings.network.clientSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("MSK-3", settings.clock.timezone.c_str());
  TEST_ASSERT_EQUAL_STRING("dev", settings.update.channel.c_str());
}

void test_load_normalizes_invalid_update_channel_to_stable() {
  FakeSettingsBackend backend;
  backend.values["update.channel"] = "beta";

  lamp::settings::AppSettingsPersistence persistence;
  const lamp::settings::AppSettings settings = persistence.load(backend);

  TEST_ASSERT_EQUAL_STRING("stable", settings.update.channel.c_str());
}

void test_load_replaces_an_unknown_timezone() {
  FakeSettingsBackend backend;
  backend.values["clock.timezone"] = "Mars/Base";

  lamp::settings::AppSettingsPersistence persistence;
  const lamp::settings::AppSettings settings = persistence.load(backend);

  TEST_ASSERT_EQUAL_STRING("UTC0", settings.clock.timezone.c_str());
}

void test_save_persists_network_clock_and_update_settings() {
  FakeSettingsBackend backend;
  lamp::settings::AppSettings settings;
  settings.network.preferredMode = lamp::network::NetworkMode::kClient;
  settings.network.accessPointName = "MYLAMP-ROOM";
  settings.network.clientSsid = "HomeWiFi";
  settings.network.clientPassword = "secret";
  settings.clock.timezone = "MSK-3";
  settings.update.channel = "dev";

  lamp::settings::AppSettingsPersistence persistence;
  persistence.save(settings, backend);

  assert_all_keys_fit_nvs_limit(backend);

  TEST_ASSERT_EQUAL_STRING("client", backend.values["network.mode"].c_str());
  TEST_ASSERT_EQUAL_STRING("MYLAMP-ROOM", backend.values["network.apName"].c_str());
  TEST_ASSERT_EQUAL_STRING("HomeWiFi", backend.values["network.clSsid"].c_str());
  TEST_ASSERT_EQUAL_STRING("secret", backend.values["network.clPass"].c_str());
  TEST_ASSERT_EQUAL_STRING("MSK-3", backend.values["clock.timezone"].c_str());
  TEST_ASSERT_EQUAL_STRING("dev", backend.values["update.channel"].c_str());
}

void test_save_normalizes_invalid_update_channel_to_stable() {
  FakeSettingsBackend backend;
  lamp::settings::AppSettings settings;
  settings.update.channel = "beta";

  lamp::settings::AppSettingsPersistence persistence;
  persistence.save(settings, backend);

  TEST_ASSERT_EQUAL_STRING("stable", backend.values["update.channel"].c_str());
}

void test_what_the_thermometer_has_learned_outlives_a_restart() {
  FakeSettingsBackend backend;
  lamp::settings::AppSettingsPersistence persistence;
  TEST_ASSERT_EQUAL_FLOAT(lamp::config::kDegreesPerWatt,
                          persistence.load(backend).thermometer.degreesPerWatt);

  for (const float learned : {2.125f, 0.0f, -0.25f}) {
    lamp::settings::AppSettings settings;
    settings.thermometer.degreesPerWatt = learned;
    persistence.save(settings, backend);
    assert_all_keys_fit_nvs_limit(backend);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, learned, persistence.load(backend).thermometer.degreesPerWatt);
  }
}

void test_settings_access_load_skips_unready_backend() {
  FakeSettingsBackend backend;
  backend.ready = false;
  backend.values["network.mode"] = "client";
  backend.values["network.clSsid"] = "HomeWiFi";

  lamp::settings::AppSettings settings;
  settings.network.preferredMode = lamp::network::NetworkMode::kAccessPoint;
  settings.network.clientSsid = "";

  const bool loaded = lamp::settings::loadSettingsIfReady(backend, settings);

  TEST_ASSERT_FALSE(loaded);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lamp::network::NetworkMode::kAccessPoint),
                        static_cast<int>(settings.network.preferredMode));
  TEST_ASSERT_EQUAL_STRING("", settings.network.clientSsid.c_str());
}

void test_settings_access_save_skips_unready_backend() {
  FakeSettingsBackend backend;
  backend.ready = false;

  lamp::settings::AppSettings settings;
  settings.network.preferredMode = lamp::network::NetworkMode::kClient;
  settings.network.clientSsid = "HomeWiFi";

  const bool saved = lamp::settings::saveSettingsIfReady(settings, backend);

  TEST_ASSERT_FALSE(saved);
  TEST_ASSERT_TRUE(backend.values.empty());
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_app_settings_exposes_update_channel);
  RUN_TEST(test_app_settings_exposes_clock_timezone);
  RUN_TEST(test_load_uses_defaults_when_storage_is_empty);
  RUN_TEST(test_load_reads_saved_network_clock_and_update_settings);
  RUN_TEST(test_load_normalizes_invalid_update_channel_to_stable);
  RUN_TEST(test_load_replaces_an_unknown_timezone);
  RUN_TEST(test_save_persists_network_clock_and_update_settings);
  RUN_TEST(test_save_normalizes_invalid_update_channel_to_stable);
  RUN_TEST(test_what_the_thermometer_has_learned_outlives_a_restart);
  RUN_TEST(test_settings_access_load_skips_unready_backend);
  RUN_TEST(test_settings_access_save_skips_unready_backend);
  return UNITY_END();
}