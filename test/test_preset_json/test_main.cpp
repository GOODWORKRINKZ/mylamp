#include <unity.h>

#include <string>

#include "live/PresetJson.h"

namespace {

void test_preset_json_round_trip_preserves_fields() {
  lamp::live::PresetModel preset;
  preset.id = "warm_waves";
  preset.name = "Warm Waves";
  preset.source = "effect warm_waves";
  preset.createdAt = "2026-03-23T18:30:00Z";
  preset.updatedAt = "2026-03-23T18:45:00Z";
  preset.tags = {"warm", "ambient"};
  preset.options.brightnessCap = 0.35f;

  const std::string json = lamp::live::buildPresetJson(preset);
  lamp::live::PresetModel parsed;

  TEST_ASSERT_TRUE(lamp::live::parsePresetJson(json, parsed));
  TEST_ASSERT_EQUAL_STRING("warm_waves", parsed.id.c_str());
  TEST_ASSERT_EQUAL_STRING("Warm Waves", parsed.name.c_str());
  TEST_ASSERT_EQUAL_STRING("effect warm_waves", parsed.source.c_str());
  TEST_ASSERT_EQUAL_STRING("2026-03-23T18:30:00Z", parsed.createdAt.c_str());
  TEST_ASSERT_EQUAL_STRING("2026-03-23T18:45:00Z", parsed.updatedAt.c_str());
  TEST_ASSERT_EQUAL_UINT32(2U, static_cast<uint32_t>(parsed.tags.size()));
  TEST_ASSERT_EQUAL_STRING("warm", parsed.tags[0].c_str());
  TEST_ASSERT_EQUAL_STRING("ambient", parsed.tags[1].c_str());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.35f, parsed.options.brightnessCap);
}

void test_preset_json_keeps_a_long_program_letter_for_letter() {
  lamp::live::PresetModel preset;
  preset.id = "largest";
  preset.name = "Самая \"большая\"";
  while (preset.source.size() < 19000) {
    preset.source += "frame f {\n  bitmap \"\"\"\n  AB\\\t..\n  \"\"\"\n}\n// огонёк\n";
  }

  lamp::live::PresetModel parsed;
  TEST_ASSERT_TRUE(lamp::live::parsePresetJson(lamp::live::buildPresetJson(preset), parsed));
  TEST_ASSERT_TRUE(parsed.source == preset.source);
  TEST_ASSERT_EQUAL_STRING(preset.name.c_str(), parsed.name.c_str());
}

void test_title_is_read_without_the_program() {
  lamp::live::PresetTitle title;

  TEST_ASSERT_TRUE(lamp::live::parsePresetTitleJson(
      "{\"id\":\"fish\",\"name\":\"Рыбка\",\"source\":\"effect a\",\"updatedAt\":\"2026-12-28\"}", title));
  TEST_ASSERT_EQUAL_STRING("fish", title.id.c_str());
  TEST_ASSERT_EQUAL_STRING("Рыбка", title.name.c_str());
  TEST_ASSERT_EQUAL_STRING("2026-12-28", title.updatedAt.c_str());
  TEST_ASSERT_FALSE(lamp::live::parsePresetTitleJson("{\"id\":\"fish\",\"name\":\"Рыбка\"}", title));
  TEST_ASSERT_FALSE(lamp::live::parsePresetTitleJson("{\"id\":\"fi", title));
  TEST_ASSERT_FALSE(lamp::live::parsePresetTitleJson("", title));
}

void test_preset_is_saved_under_the_id_of_its_address() {
  const std::string request =
      "{\"id\":\"another\",\"name\":\"Рыбка\",\"source\":\"effect a\",\"options\":{\"brightnessCap\":1}}";
  lamp::live::PresetModel preset;

  TEST_ASSERT_TRUE(lamp::live::parsePresetRequestJson(request, "fish", preset));
  TEST_ASSERT_EQUAL_STRING("fish", preset.id.c_str());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, preset.options.brightnessCap);
  TEST_ASSERT_FALSE(lamp::live::parsePresetRequestJson("{\"name\":\"Рыбка\"}", "fish", preset));
  TEST_ASSERT_FALSE(lamp::live::parsePresetRequestJson(
      "{\"name\":\"Рыбка\",\"source\":\"effect a\",\"tags\":[1]}", "fish", preset));
}

void test_preset_json_rejects_missing_required_fields() {
  lamp::live::PresetModel parsed;

  TEST_ASSERT_FALSE(lamp::live::parsePresetJson(
      "{\"name\":\"Warm Waves\",\"source\":\"effect warm_waves\"}", parsed));
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_preset_json_round_trip_preserves_fields);
  RUN_TEST(test_preset_json_keeps_a_long_program_letter_for_letter);
  RUN_TEST(test_title_is_read_without_the_program);
  RUN_TEST(test_preset_is_saved_under_the_id_of_its_address);
  RUN_TEST(test_preset_json_rejects_missing_required_fields);
  return UNITY_END();
}
