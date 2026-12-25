#include <unity.h>

#include <string>
#include <vector>

#include "live/PictureMemory.h"
#include "live/runtime/LiveProgramService.h"
#include "storage/IFileStore.h"
#include "web/LiveApi.h"

namespace {

class NoFileStore : public lamp::storage::IFileStore {
 public:
  bool isReady() const override {
    return false;
  }
  bool writeText(const std::string&, const std::string&) override {
    return false;
  }
  bool readText(const std::string&, std::string&) const override {
    return false;
  }
  bool remove(const std::string&) override {
    return false;
  }
  std::vector<std::string> list(const std::string&) const override {
    return {};
  }
};

NoFileStore g_noFileStore;
lamp::live::PictureMemory g_pictureMemory(g_noFileStore);

const char* kValidSource =
    "effect \"dot\"\n"
    "sprite dot {\n"
    "  bitmap \"\"\"\n"
    "  #\n"
    "  \"\"\"\n"
    "}\n"
    "layer dot1 {\n"
    "  use dot\n"
    "  color rgb(200, 40, 10)\n"
    "  x = 1\n"
    "  y = 2\n"
    "  scale = 1\n"
    "  visible = 1\n"
    "}\n";

void test_live_validate_returns_ok_for_valid_source() {
  lamp::live::runtime::LiveProgramService service;

  const lamp::web::LiveApiResponse response =
      lamp::web::handleLiveValidateRequest(service, std::string("{\"source\":\"") +
                                                        "effect \\\"dot\\\"\\n"
                                                        "sprite dot {\\n"
                                                        "  bitmap \\\"\\\"\\\"\\n"
                                                        "  #\\n"
                                                        "  \\\"\\\"\\\"\\n"
                                                        "}\\n"
                                                        "layer dot1 {\\n"
                                                        "  use dot\\n"
                                                        "  color rgb(200, 40, 10)\\n"
                                                        "  x = 1\\n"
                                                        "  y = 2\\n"
                                                        "  scale = 1\\n"
                                                        "  visible = 1\\n"
                                                        "}\\n\"}");

  TEST_ASSERT_EQUAL_INT(200, response.statusCode);
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(response.body.find("\"ok\":true")));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(response.body.find("\"errors\":[]")));
}

void test_live_validate_returns_diagnostics_for_invalid_source() {
  lamp::live::runtime::LiveProgramService service;

  const lamp::web::LiveApiResponse response =
      lamp::web::handleLiveValidateRequest(service,
                                           "{\"source\":\"effect \\\"broken\\\"\\nlayer x {\\n  rotate = 45\\n}\\n\"}");

  TEST_ASSERT_EQUAL_INT(400, response.statusCode);
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(response.body.find("\"ok\":false")));
  TEST_ASSERT_NOT_EQUAL(-1,
                        static_cast<int>(response.body.find("Свойство слоя не поддерживается в v1")));
}

void test_live_run_activates_program_for_valid_source() {
  lamp::live::runtime::LiveProgramService service;

  const lamp::web::LiveApiResponse response =
      lamp::web::handleLiveRunRequest(service, g_pictureMemory, std::string("{\"source\":\"") +
                                                   "effect \\\"dot\\\"\\n"
                                                   "sprite dot {\\n"
                                                   "  bitmap \\\"\\\"\\\"\\n"
                                                   "  #\\n"
                                                   "  \\\"\\\"\\\"\\n"
                                                   "}\\n"
                                                   "layer dot1 {\\n"
                                                   "  use dot\\n"
                                                   "  color rgb(200, 40, 10)\\n"
                                                   "  x = 1\\n"
                                                   "  y = 2\\n"
                                                   "  scale = 1\\n"
                                                   "  visible = 1\\n"
                                                   "}\\n\"}");

  TEST_ASSERT_EQUAL_INT(200, response.statusCode);
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(response.body.find("\"ok\":true")));
  TEST_ASSERT_TRUE(service.state().active);
  TEST_ASSERT_TRUE(service.state().temporary);
}

void test_live_run_rejects_invalid_json() {
  lamp::live::runtime::LiveProgramService service;

  const lamp::web::LiveApiResponse response = lamp::web::handleLiveRunRequest(service, g_pictureMemory, "{bad json}");

  TEST_ASSERT_EQUAL_INT(400, response.statusCode);
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(response.body.find("Некорректный JSON запроса")));
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_live_validate_returns_ok_for_valid_source);
  RUN_TEST(test_live_validate_returns_diagnostics_for_invalid_source);
  RUN_TEST(test_live_run_activates_program_for_valid_source);
  RUN_TEST(test_live_run_rejects_invalid_json);
  return UNITY_END();
}