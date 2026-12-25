#pragma once

#include <Preferences.h>

#include <string>

#include "settings/AppSettingsPersistence.h"

namespace lamp::settings {

class PreferencesSettingsBackend : public ISettingsBackend {
 public:
  explicit PreferencesSettingsBackend(const char* namespaceName = "mylamp");
  ~PreferencesSettingsBackend() override;

  bool begin();
  bool isReady() const override;
  bool getString(const char* key, std::string& value) const override;
  void putString(const char* key, const std::string& value) override;

 private:
  std::string namespaceName_;
  mutable Preferences preferences_;
  bool ready_ = false;
};

}  // namespace lamp::settings
