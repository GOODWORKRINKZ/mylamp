#include "update/RunningImage.h"

#include <esp_ota_ops.h>

// The Arduino core accepts a new image before setup() has even run, which makes the probation
// pointless. Returning true here leaves the decision to the lamp.
extern "C" bool verifyRollbackLater() {
  return true;
}

namespace lamp::update {

bool isRunningImageOnProbation() {
  esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
         state == ESP_OTA_IMG_PENDING_VERIFY;
}

void keepRunningImage() {
  esp_ota_mark_app_valid_cancel_rollback();
}

void returnToPreviousImage() {
  esp_ota_mark_app_invalid_rollback_and_reboot();
}

}  // namespace lamp::update
