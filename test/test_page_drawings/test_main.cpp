// Drawings made on the page of the lamp: the page plays them in the browser, and what it shows
// there is what the lamp must show. drawings.json is written by frontend/test/drawing.test.mjs.

#include <ArduinoJson.h>
#include <unity.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "FrameBuffer.h"
#include "MatrixLayout.h"
#include "live/Diagnostic.h"
#include "live/dsl/Parser.h"
#include "live/runtime/Compiler.h"
#include "live/runtime/Executor.h"

namespace {

// The browser counts in double precision, the lamp in fixed point.
constexpr int kTolerance = 3;
constexpr size_t kJsonCapacity = 512 * 1024;

std::string readFile(const char* path) {
  std::ifstream file(path);
  std::stringstream buffer;
  buffer << file.rdbuf();
  return buffer.str();
}

int channelAt(const char* frame, int index) {
  return static_cast<int>(std::stoul(std::string(frame + index * 2, 2), nullptr, 16));
}

void compareWithThePage(JsonObjectConst drawing) {
  const char* name = drawing["name"];
  const char* expected = drawing["frame"];
  lamp::live::dsl::Program program;
  lamp::live::runtime::CompiledProgram compiled;
  lamp::live::runtime::Compiler compiler;
  std::vector<lamp::live::Diagnostic> diagnostics;
  const bool ready = lamp::live::dsl::parseProgram(drawing["source"].as<std::string>(), program, diagnostics) &&
                     compiler.compile(program, compiled, diagnostics);
  TEST_ASSERT_TRUE_MESSAGE(ready, diagnostics.empty() ? name : diagnostics[0].message.c_str());

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::ExecutionContext context;
  context.timeSeconds = drawing["t"];
  lamp::live::runtime::Executor executor;
  executor.render(compiled, context, frameBuffer);

  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 32; ++x) {
      const lamp::Rgb pixel = frameBuffer.getPixel(static_cast<int16_t>(y), static_cast<int16_t>(x));
      const int first = (y * 32 + x) * 3;
      const std::string place = std::string(name) + ": x " + std::to_string(x) + ", y " + std::to_string(y);
      TEST_ASSERT_INT_WITHIN_MESSAGE(kTolerance, channelAt(expected, first), pixel.r, place.c_str());
      TEST_ASSERT_INT_WITHIN_MESSAGE(kTolerance, channelAt(expected, first + 1), pixel.g, place.c_str());
      TEST_ASSERT_INT_WITHIN_MESSAGE(kTolerance, channelAt(expected, first + 2), pixel.b, place.c_str());
    }
  }
}

void test_the_lamp_shows_a_drawing_as_the_page_does() {
  const std::string json = readFile("test/test_page_drawings/drawings.json");
  DynamicJsonDocument document(kJsonCapacity);
  TEST_ASSERT_TRUE(deserializeJson(document, json) == DeserializationError::Ok);
  const JsonArrayConst drawings = document.as<JsonArrayConst>();
  TEST_ASSERT_GREATER_THAN(0, static_cast<int>(drawings.size()));
  for (const JsonObjectConst drawing : drawings) {
    compareWithThePage(drawing);
  }
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_the_lamp_shows_a_drawing_as_the_page_does);
  return UNITY_END();
}
