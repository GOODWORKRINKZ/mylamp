#include <unity.h>

#include <string>
#include <vector>

#include "FrameBuffer.h"
#include "MatrixLayout.h"
#include "live/Diagnostic.h"
#include "live/dsl/Parser.h"
#include "live/runtime/Compiler.h"
#include "live/runtime/Executor.h"
#include "live/runtime/ExpressionEval.h"
#include "live/runtime/LiveProgramService.h"

#include <cmath>
#include <cstdio>

namespace {

// NOTE: FrameBuffer::getPixel(row, col) takes physical coordinates: row = DSL y (height),
// col = DSL x (around the cylinder). Tests below therefore call getPixel(y, x).
bool compileSource(const std::string& source, lamp::live::runtime::CompiledProgram& compiledProgram,
                   std::vector<lamp::live::Diagnostic>& diagnostics) {
  lamp::live::dsl::Program program;
  if (!lamp::live::dsl::parseProgram(source, program, diagnostics)) {
    return false;
  }

  lamp::live::runtime::Compiler compiler;
  return compiler.compile(program, compiledProgram, diagnostics);
}

void test_executor_projects_sprite_bitmap_to_framebuffer() {
  const std::string source =
      "effect \"dot\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer dot1 {\n"
      "  use dot\n"
      "  color rgb(255, 10, 20)\n"
      "  x = 2\n"
      "  y = 3\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  const lamp::Rgb pixel = frameBuffer.getPixel(3, 2);
  TEST_ASSERT_EQUAL_UINT8(255U, pixel.r);
  TEST_ASSERT_EQUAL_UINT8(10U, pixel.g);
  TEST_ASSERT_EQUAL_UINT8(20U, pixel.b);
}

void test_executor_applies_layer_order_last_layer_wins() {
  const std::string source =
      "effect \"stack\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer bottom {\n"
      "  use dot\n"
      "  color rgb(255, 0, 0)\n"
      "  x = 5\n"
      "  y = 4\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n"
      "layer top {\n"
      "  use dot\n"
      "  color rgb(0, 0, 255)\n"
      "  x = 5\n"
      "  y = 4\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  const lamp::Rgb pixel = frameBuffer.getPixel(4, 5);
  TEST_ASSERT_EQUAL_UINT8(0U, pixel.r);
  TEST_ASSERT_EQUAL_UINT8(0U, pixel.g);
  TEST_ASSERT_EQUAL_UINT8(255U, pixel.b);
}

void test_executor_applies_animated_x_y_and_scale() {
  const std::string source =
      "effect \"moving\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer mover {\n"
      "  use dot\n"
      "  color rgb(20, 220, 40)\n"
      "  x = 1 + t * 2\n"
      "  y = 2 + t\n"
      "  scale = 1 + t\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  context.timeSeconds = 1.0f;
  executor.render(compiledProgram, context, frameBuffer);

  const lamp::Rgb topLeft = frameBuffer.getPixel(3, 3);
  const lamp::Rgb bottomRight = frameBuffer.getPixel(4, 4);
  TEST_ASSERT_EQUAL_UINT8(20U, topLeft.r);
  TEST_ASSERT_EQUAL_UINT8(220U, topLeft.g);
  TEST_ASSERT_EQUAL_UINT8(40U, topLeft.b);
  TEST_ASSERT_EQUAL_UINT8(20U, bottomRight.r);
  TEST_ASSERT_EQUAL_UINT8(220U, bottomRight.g);
  TEST_ASSERT_EQUAL_UINT8(40U, bottomRight.b);
}

void test_executor_uses_sensor_function_stubs() {
  const std::string source =
      "effect \"sensor\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer sensorDot {\n"
      "  use dot\n"
      "  color rgb(0, 120, 255)\n"
      "  x = temp() / 10\n"
      "  y = humidity() / 20\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  context.temperatureC = 30.0f;
  context.humidityPercent = 40.0f;
  executor.render(compiledProgram, context, frameBuffer);

  const lamp::Rgb pixel = frameBuffer.getPixel(2, 3);
  TEST_ASSERT_EQUAL_UINT8(0U, pixel.r);
  TEST_ASSERT_EQUAL_UINT8(120U, pixel.g);
  TEST_ASSERT_EQUAL_UINT8(255U, pixel.b);
}

void test_executor_evaluates_modulo_operator() {
  const std::string source =
      "effect \"mod\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer mod1 {\n"
      "  use dot\n"
      "  color rgb(100, 50, 25)\n"
      "  x = 7 % 3\n"
      "  y = 10 % 4\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(diagnostics.size()));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  // 7 % 3 = 1, 10 % 4 = 2
  const lamp::Rgb pixel = frameBuffer.getPixel(2, 1);
  TEST_ASSERT_EQUAL_UINT8(100U, pixel.r);
  TEST_ASSERT_EQUAL_UINT8(50U, pixel.g);
  TEST_ASSERT_EQUAL_UINT8(25U, pixel.b);
}

void test_compiler_reports_line_number_in_expression_error() {
  const std::string source =
      "effect \"bad\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer broken {\n"
      "  use dot\n"
      "  color rgb(255, 0, 0)\n"
      "  x = 1 + bogus_var\n"
      "  y = 0\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_FALSE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_TRUE(diagnostics.size() >= 1U);
  // "x = 1 + bogus_var" is on line 10
  TEST_ASSERT_EQUAL_UINT32(10U, diagnostics[0].line);
}

void test_executor_rotates_sprite_around_its_center() {
  const std::string source =
      "effect \"rotate\"\n"
      "sprite bar {\n"
      "  bitmap \"\"\"\n"
      "  ##\n"
      "  \"\"\"\n"
      "}\n"
      "layer bar1 {\n"
      "  use bar\n"
      "  color rgb(70, 140, 210)\n"
      "  x = 10\n"
      "  y = 5\n"
      "  scale = 1\n"
      "  rotation = 1.5707963\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(diagnostics.size()));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  const lamp::Rgb upperPixel = frameBuffer.getPixel(5, 11);
  const lamp::Rgb lowerPixel = frameBuffer.getPixel(6, 11);
  TEST_ASSERT_EQUAL_UINT8(70U, upperPixel.r);
  TEST_ASSERT_EQUAL_UINT8(140U, upperPixel.g);
  TEST_ASSERT_EQUAL_UINT8(210U, upperPixel.b);
  TEST_ASSERT_EQUAL_UINT8(70U, lowerPixel.r);
  TEST_ASSERT_EQUAL_UINT8(140U, lowerPixel.g);
  TEST_ASSERT_EQUAL_UINT8(210U, lowerPixel.b);

  const lamp::Rgb originalLeft = frameBuffer.getPixel(5, 10);
  const lamp::Rgb originalRight = frameBuffer.getPixel(5, 11);
  TEST_ASSERT_EQUAL_UINT8(0U, originalLeft.r);
  TEST_ASSERT_EQUAL_UINT8(0U, originalLeft.g);
  TEST_ASSERT_EQUAL_UINT8(0U, originalLeft.b);
  TEST_ASSERT_EQUAL_UINT8(70U, originalRight.r);
}

void test_executor_add_blend_accumulates_color() {
  const std::string source =
      "effect \"additive\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer base {\n"
      "  use dot\n"
      "  color rgb(120, 40, 10)\n"
      "  x = 7\n"
      "  y = 6\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n"
      "layer glow {\n"
      "  use dot\n"
      "  color rgb(150, 80, 250)\n"
      "  x = 7\n"
      "  y = 6\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  blend = add\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  const lamp::Rgb pixel = frameBuffer.getPixel(6, 7);
  TEST_ASSERT_EQUAL_UINT8(255U, pixel.r);
  TEST_ASSERT_EQUAL_UINT8(120U, pixel.g);
  TEST_ASSERT_EQUAL_UINT8(255U, pixel.b);
}

void test_executor_multiply_blend_modulates_existing_color() {
  const std::string source =
      "effect \"multiply\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer base {\n"
      "  use dot\n"
      "  color rgb(200, 100, 50)\n"
      "  x = 4\n"
      "  y = 8\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n"
      "layer mask {\n"
      "  use dot\n"
      "  color rgb(128, 255, 64)\n"
      "  x = 4\n"
      "  y = 8\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  blend = multiply\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  const lamp::Rgb pixel = frameBuffer.getPixel(8, 4);
  TEST_ASSERT_EQUAL_UINT8(100U, pixel.r);
  TEST_ASSERT_EQUAL_UINT8(100U, pixel.g);
  TEST_ASSERT_EQUAL_UINT8(12U, pixel.b);
}

void test_compiler_rejects_unknown_blend_mode_with_line_number() {
  const std::string source =
      "effect \"bad_blend\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer broken {\n"
      "  use dot\n"
      "  color rgb(255, 0, 0)\n"
      "  x = 0\n"
      "  y = 0\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  blend = overlay\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_FALSE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_TRUE(diagnostics.size() >= 1U);
  TEST_ASSERT_EQUAL_UINT32(14U, diagnostics[0].line);
}

void test_executor_renders_text_as_sprite() {
  const std::string source =
      "effect \"text_test\"\n"
      "text msg \"AB\"\n"
      "layer label {\n"
      "  use msg\n"
      "  color rgb(200, 100, 50)\n"
      "  x = 0\n"
      "  y = 0\n"
      "  scale = 1\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(diagnostics.size()));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  // 'A' glyph: .#. / #.# / ### / #.# / #.#
  // Top-center pixel of 'A' at (1, 0) should be lit
  const lamp::Rgb topA = frameBuffer.getPixel(0, 1);
  TEST_ASSERT_EQUAL_UINT8(200U, topA.r);
  TEST_ASSERT_EQUAL_UINT8(100U, topA.g);
  TEST_ASSERT_EQUAL_UINT8(50U, topA.b);

  // Top-left pixel of 'A' at (0, 0) should be empty
  const lamp::Rgb emptyA = frameBuffer.getPixel(0, 0);
  TEST_ASSERT_EQUAL_UINT8(0U, emptyA.r);

  // Gap between 'A' and 'B' at column 3 should be empty
  const lamp::Rgb gap = frameBuffer.getPixel(0, 3);
  TEST_ASSERT_EQUAL_UINT8(0U, gap.r);

  // 'B' starts at column 4. Glyph: ##. / #.# / ##. / #.# / ##.
  // Top-left pixel of 'B' at (4, 0) should be lit
  const lamp::Rgb topB = frameBuffer.getPixel(0, 4);
  TEST_ASSERT_EQUAL_UINT8(200U, topB.r);
  TEST_ASSERT_EQUAL_UINT8(100U, topB.g);
  TEST_ASSERT_EQUAL_UINT8(50U, topB.b);
}

void test_expression_at_depth_limit_succeeds() {
  // Generate sin(sin(...sin(t)...)) nested exactly 31 deep (under the 32 limit).
  constexpr int kDepth = 31;
  std::string expr = "t";
  for (int i = 0; i < kDepth; ++i) {
    expr = "sin(" + expr + ")";
  }

  const std::string source =
      "effect \"deep_ok\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer d1 {\n"
      "  use dot\n"
      "  color rgb(100, 0, 0)\n"
      "  x = " + expr + "\n"
      "  y = 0\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  context.timeSeconds = 0.5f;
  executor.render(compiledProgram, context, frameBuffer);

  // sin(0.5) ≈ 0.479... after 31 more sin() calls converges near 0.
  // The sprite pixel should be rendered somewhere; the key is that render didn't crash.
  // We just verify at least one pixel was lit (not all black due to crash/clamp).
  bool anyLit = false;
  for (uint16_t i = 0; i < frameBuffer.size(); ++i) {
    const lamp::Rgb p = frameBuffer.pixelAtIndex(i);
    if (p.r > 0 || p.g > 0 || p.b > 0) {
      anyLit = true;
      break;
    }
  }
  TEST_ASSERT_TRUE(anyLit);
}

void test_deeply_nested_expression_is_rejected_with_diagnostic() {
  // Generate sin(sin(...sin(t)...)) nested 40 deep (exceeds the 32 limit).
  // The parser is recursive, so the limit protects the device stack; the compiler must
  // refuse the program with a readable diagnostic instead of silently rendering zeros.
  constexpr int kDepth = 40;
  std::string expr = "t";
  for (int i = 0; i < kDepth; ++i) {
    expr = "sin(" + expr + ")";
  }

  const std::string source =
      "effect \"deep_bad\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer d1 {\n"
      "  use dot\n"
      "  color rgb(0, 100, 0)\n"
      "  x = " + expr + "\n"
      "  y = 0\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_FALSE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_TRUE(diagnostics.size() >= 1U);
  TEST_ASSERT_EQUAL_UINT32(10U, diagnostics[0].line);
  TEST_ASSERT_NOT_EQUAL(
      -1, static_cast<int>(diagnostics[0].message.find("Слишком глубокая вложенность")));
}

void test_executor_renders_correct_sprite_frame() {
  const std::string source =
      "effect \"frames\"\n"
      "sprite cat {\n"
      "  frame walk1 {\n"
      "    bitmap \"\"\"\n"
      "    #.\n"
      "    \"\"\"\n"
      "  }\n"
      "  frame walk2 {\n"
      "    bitmap \"\"\"\n"
      "    .#\n"
      "    \"\"\"\n"
      "  }\n"
      "}\n"
      "layer cat1 {\n"
      "  use cat\n"
      "  color rgb(255, 255, 255)\n"
      "  x = 0\n"
      "  y = 0\n"
      "  scale = 1\n"
      "  frame = 0\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  // Frame 0: pixel at (0,0) should be lit, (1,0) empty
  const lamp::Rgb px0 = frameBuffer.getPixel(0, 0);
  TEST_ASSERT_EQUAL_UINT8(255U, px0.r);
  const lamp::Rgb px1 = frameBuffer.getPixel(0, 1);
  TEST_ASSERT_EQUAL_UINT8(0U, px1.r);
}

void test_executor_frame_expression_modulo() {
  // 3-frame sprite, frame = (t * 4) % 3 — verify cycling
  const std::string source =
      "effect \"cycle\"\n"
      "sprite tri {\n"
      "  frame a {\n"
      "    bitmap \"\"\"\n"
      "    #..\n"
      "    \"\"\"\n"
      "  }\n"
      "  frame b {\n"
      "    bitmap \"\"\"\n"
      "    .#.\n"
      "    \"\"\"\n"
      "  }\n"
      "  frame c {\n"
      "    bitmap \"\"\"\n"
      "    ..#\n"
      "    \"\"\"\n"
      "  }\n"
      "}\n"
      "layer t1 {\n"
      "  use tri\n"
      "  color rgb(255, 255, 255)\n"
      "  x = 0\n"
      "  y = 0\n"
      "  scale = 1\n"
      "  frame = (t * 4) % 3\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;

  // t=0: frame = 0 → pixel at (0,0)
  {
    lamp::live::runtime::ExecutionContext context;
    context.timeSeconds = 0.0f;
    executor.render(compiledProgram, context, frameBuffer);
    TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(0, 0).r);
    TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(0, 1).r);
  }

  // t=0.5: frame = 2 % 3 = 2 → pixel at (2,0)
  {
    lamp::live::runtime::ExecutionContext context;
    context.timeSeconds = 0.5f;
    frameBuffer.clear();
    executor.render(compiledProgram, context, frameBuffer);
    TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(0, 2).r);
    TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(0, 0).r);
  }
}

void test_executor_for_loop_unrolls_layers() {
  const std::string source =
      "effect \"unrolled\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "for i = 0; i < 3; i = i + 1 {\n"
      "  layer s {\n"
      "    use dot\n"
      "    color rgb(100, 0, 0)\n"
      "    x = i * 5\n"
      "    y = 0\n"
      "    scale = 1\n"
      "    visible = 1\n"
      "  }\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(diagnostics.size()));

  // 3 unrolled layers
  TEST_ASSERT_EQUAL_UINT32(3U, static_cast<uint32_t>(compiledProgram.layers.size()));
  TEST_ASSERT_EQUAL_STRING("s_0", compiledProgram.layers[0].name.c_str());
  TEST_ASSERT_EQUAL_STRING("s_1", compiledProgram.layers[1].name.c_str());
  TEST_ASSERT_EQUAL_STRING("s_2", compiledProgram.layers[2].name.c_str());

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  // Layer s_0 at x=0, s_1 at x=5, s_2 at x=10
  TEST_ASSERT_EQUAL_UINT8(100U, frameBuffer.getPixel(0, 0).r);
  TEST_ASSERT_EQUAL_UINT8(100U, frameBuffer.getPixel(0, 5).r);
  TEST_ASSERT_EQUAL_UINT8(100U, frameBuffer.getPixel(0, 10).r);
  // Position at x=3 should be empty
  TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(0, 3).r);
}

void test_executor_single_frame_sprite_still_works() {
  // Old-style single-bitmap sprite — backward compat (D-04)
  const std::string source =
      "effect \"oldschool\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer dot1 {\n"
      "  use dot\n"
      "  color rgb(50, 200, 100)\n"
      "  x = 5\n"
      "  y = 7\n"
      "  scale = 1\n"
      "  rotation = 0\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(diagnostics.size()));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  const lamp::Rgb pixel = frameBuffer.getPixel(7, 5);
  TEST_ASSERT_EQUAL_UINT8(50U, pixel.r);
  TEST_ASSERT_EQUAL_UINT8(200U, pixel.g);
  TEST_ASSERT_EQUAL_UINT8(100U, pixel.b);
}

void test_executor_frame_index_bounded() {
  // 2-frame sprite, frame=99 → renders frame 1 (99 % 2 = 1)
  const std::string source =
      "effect \"bounded\"\n"
      "sprite two {\n"
      "  frame a {\n"
      "    bitmap \"\"\"\n"
      "    #.\n"
      "    \"\"\"\n"
      "  }\n"
      "  frame b {\n"
      "    bitmap \"\"\"\n"
      "    .#\n"
      "    \"\"\"\n"
      "  }\n"
      "}\n"
      "layer t1 {\n"
      "  use two\n"
      "  color rgb(255, 255, 255)\n"
      "  x = 0\n"
      "  y = 0\n"
      "  scale = 1\n"
      "  frame = 99\n"
      "  visible = 1\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

  // Frame 1: pixel at (1,0) should be lit (99 % 2 = 1)
  TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(0, 0).r);
  TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(0, 1).r);
}

void test_executor_max_unrolled_layers_enforced() {
  // Create a for-loop that exceeds kMaxUnrolledLayers (64)
  std::string source =
      "effect \"overflow\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "for i = 0; i < 70; i = i + 1 {\n"
      "  layer s {\n"
      "    use dot\n"
      "    color rgb(255, 0, 0)\n"
      "    x = 0\n"
      "    y = 0\n"
      "    scale = 1\n"
      "    visible = 1\n"
      "  }\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_FALSE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_TRUE(diagnostics.size() >= 1U);
  // Should contain "Слишком много слоёв" diagnostic
  TEST_ASSERT_NOT_EQUAL(
      -1,
      static_cast<int>(diagnostics[0].message.find("Слишком много слоёв после развёртки for")));
}


std::string wrapDotLayer(const std::string& layerBody, const std::string& prelude = "") {
  return "effect \"t\"\n" + prelude +
         "sprite dot {\n"
         "  bitmap \"\"\"\n"
         "  #\n"
         "  \"\"\"\n"
         "}\n"
         "layer l {\n"
         "  use dot\n" + layerBody +
         "}\n";
}

void renderOnce(const std::string& source, lamp::FrameBuffer& frameBuffer, float timeSeconds = 0.0f) {
  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  const bool compiled = compileSource(source, compiledProgram, diagnostics);
  if (!compiled) {
    for (const auto& d : diagnostics) {
      printf("  diag line %u: %s\n", d.line, d.message.c_str());
    }
  }
  TEST_ASSERT_TRUE(compiled);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  context.timeSeconds = timeSeconds;
  executor.render(compiledProgram, context, frameBuffer);
}

void test_for_loop_accepts_lte_operator() {
  const std::string source =
      "effect \"lte\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "for k = 0; k <= 2; k = k + 1 {\n"
      "  layer s {\n"
      "    use dot\n"
      "    color rgb(10, 20, 30)\n"
      "    x = k * 4\n"
      "    y = 1\n"
      "  }\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(3U, static_cast<uint32_t>(compiledProgram.layers.size()));
}

void test_for_loop_variable_can_share_letters_with_functions() {
  // Old string substitution turned `sin` into `s0n` for loop variable `i`.
  const std::string source =
      "effect \"loopvar\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "for i = 1; i < 3; i = i + 1 {\n"
      "  layer s {\n"
      "    use dot\n"
      "    color rgb(100, 0, 0)\n"
      "    x = i * 5 + 0 * sin(i) + 0 * min(i, 1)\n"
      "    y = i\n"
      "  }\n"
      "}\n";

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  // DSL (x=5, y=1) → physical (1, 5); DSL (x=10, y=2) → physical (2, 10)
  TEST_ASSERT_EQUAL_UINT8(100U, frameBuffer.getPixel(1, 5).r);
  TEST_ASSERT_EQUAL_UINT8(100U, frameBuffer.getPixel(2, 10).r);
}

void test_for_loop_counts_down_with_negative_step() {
  const std::string source =
      "effect \"down\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "for k = 3; k > 0; k = k - 1 {\n"
      "  layer s {\n"
      "    use dot\n"
      "    x = k\n"
      "    y = 0\n"
      "  }\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(3U, static_cast<uint32_t>(compiledProgram.layers.size()));
  TEST_ASSERT_EQUAL_STRING("s_3", compiledProgram.layers[0].name.c_str());
}

void test_for_loop_zero_step_is_rejected() {
  const std::string source =
      "effect \"zero\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "for k = 0; k < 3; k = 0 {\n"
      "  layer s {\n"
      "    use dot\n"
      "  }\n"
      "}\n";

  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_FALSE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_TRUE(diagnostics.size() >= 1U);
  TEST_ASSERT_EQUAL_UINT32(7U, diagnostics[0].line);
}

void test_new_math_functions_and_or_operator() {
  // x = floor(2.7) + fract(0.25) * 4 + sqrt(16) = 2 + 1 + 4 = 7
  // y = if(0 || 1, 3, 9) + step(5, 2) + pow(2, 0) * 0 = 3
  const std::string source = wrapDotLayer(
      "  color rgb(255, 255, 255)\n"
      "  x = floor(2.7) + fract(0.25) * 4 + sqrt(16)\n"
      "  y = if(0 || 1, 3, 9) + step(5, 2) + pow(2, 0) * 0\n");
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(3, 7).r);
}

void test_tri_ease_and_constants() {
  // tri(0.5) = 1, tri(0.25) = 0.5, ease(0.5) = 0.5, pi ≈ 3.14, w = 32, h = 16
  const std::string source = wrapDotLayer(
      "  color rgb(255, 255, 255)\n"
      "  x = tri(0.5) * 4 + tri(0.25) * 8 + ease(0.5) * 4\n"
      "  y = floor(pi) + w / 32 + h / 16\n");
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  // x = 4 + 4 + 2 = 10, y = 3 + 1 + 1 = 5
  TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(5, 10).r);
}

void test_dist_wraps_around_cylinder() {
  // Around the cylinder x=31 and x=0 are neighbours → dist = 1.
  const std::string source = wrapDotLayer(
      "  color rgb(255, 255, 255)\n"
      "  x = dist(31, 0, 0, 0)\n"
      "  y = dist(0, 0, 0, 3)\n");
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(3, 1).r);
}

void test_noise_stays_in_unit_range_and_is_smooth() {
  float previous = lamp::live::runtime::valueNoise(0.0f, 0.0f, 1.7f);
  for (int i = 1; i < 400; ++i) {
    const float x = static_cast<float>(i) * 0.05f;
    const float value = lamp::live::runtime::valueNoise(x, x * 0.3f, 1.7f);
    TEST_ASSERT_TRUE(value >= 0.0f && value <= 1.0f);
    TEST_ASSERT_TRUE(std::fabs(value - previous) < 0.25f);
    previous = value;
  }
}

void test_fast_sin_matches_libm() {
  for (int i = -200; i < 200; ++i) {
    const float angle = static_cast<float>(i) * 0.137f;
    TEST_ASSERT_FLOAT_WITHIN(0.001f, std::sin(angle), lamp::live::runtime::fastSin(angle));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, std::cos(angle), lamp::live::runtime::fastCos(angle));
  }
  // Large arguments (long uptime) must stay accurate too.
  TEST_ASSERT_FLOAT_WITHIN(0.01f, std::sin(12345.5f), lamp::live::runtime::fastSin(12345.5f));
}

void test_pixel_variables_follow_layer_axes() {
  // Full-screen sprite; color encodes the pixel's DSL coordinates.
  std::string rows;
  for (int r = 0; r < 16; ++r) rows += std::string(32, '#') + "\n";
  const std::string source =
      "effect \"axes\"\n"
      "sprite full {\n"
      "  bitmap \"\"\"\n" + rows +
      "  \"\"\"\n"
      "}\n"
      "layer l {\n"
      "  use full\n"
      "  color rgb(x * 8, y * 16, nx * 255)\n"
      "  x = 0\n"
      "  y = 0\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  // DSL (x=3, y=2) → physical (row=2, col=3)
  const lamp::Rgb p = frameBuffer.getPixel(2, 3);
  TEST_ASSERT_EQUAL_UINT8(24U, p.r);
  TEST_ASSERT_EQUAL_UINT8(32U, p.g);
  TEST_ASSERT_EQUAL_UINT8(24U, p.b);  // nx = 3/32 → 23.9 → 24
  // DSL (x=31, y=15)
  const lamp::Rgb q = frameBuffer.getPixel(15, 31);
  TEST_ASSERT_EQUAL_UINT8(248U, q.r);
  TEST_ASSERT_EQUAL_UINT8(240U, q.g);
}

void test_hoisted_evaluation_matches_direct_formula() {
  std::string rows;
  for (int r = 0; r < 16; ++r) rows += std::string(32, '#') + "\n";
  const std::string source =
      "effect \"hoist\"\n"
      "sprite full {\n"
      "  bitmap \"\"\"\n" + rows +
      "  \"\"\"\n"
      "}\n"
      "layer l {\n"
      "  use full\n"
      "  color hsv(t * 20 + x * 5, 1, 0.5 + 0.5 * sin(y * 0.4 + t))\n"
      "  x = 0\n"
      "  y = 0\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  const float t = 2.0f;
  renderOnce(source, frameBuffer, t);
  for (int y = 0; y < 16; y += 5) {
    for (int x = 0; x < 32; x += 7) {
      const lamp::Rgb expected = lamp::live::runtime::hsvToRgb(
          t * 20.0f + x * 5.0f, 1.0f,
          0.5f + 0.5f * lamp::live::runtime::fastSin(y * 0.4f + t));
      const lamp::Rgb actual = frameBuffer.getPixel(y, x);
      TEST_ASSERT_UINT8_WITHIN(1, expected.r, actual.r);
      TEST_ASSERT_UINT8_WITHIN(1, expected.g, actual.g);
      TEST_ASSERT_UINT8_WITHIN(1, expected.b, actual.b);
    }
  }
}

void test_compiler_marks_per_pixel_nodes_only_when_needed() {
  const std::string flat = wrapDotLayer("  color rgb(255, 10 + t, 0)\n  x = 1\n  y = 1\n");
  lamp::live::runtime::CompiledProgram program;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(flat, program, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(program.layers[0].pixelNodes.size()));

  const std::string perPixel = wrapDotLayer("  color rgb(x * 2, 10 + t, 0)\n  x = 1\n  y = 1\n");
  lamp::live::runtime::CompiledProgram program2;
  TEST_ASSERT_TRUE(compileSource(perPixel, program2, diagnostics));
  // x and x*2 depend on x only → xNodes; the t branch is frame-level and never listed.
  TEST_ASSERT_EQUAL_UINT32(2U, static_cast<uint32_t>(program2.layers[0].xNodes.size()));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(program2.layers[0].yNodes.size()));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(program2.layers[0].pixelNodes.size()));
}

void test_constant_folding_collapses_pure_subtrees() {
  const std::string source = wrapDotLayer("  color rgb(255, 255, 255)\n  x = (2 + 3) * 2 - 1\n  y = 7 % 4\n");
  lamp::live::runtime::CompiledProgram program;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, program, diagnostics));
  const auto& layer = program.layers[0];
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lamp::live::runtime::ExpressionOp::kConstant),
                        static_cast<int>(program.expressions[layer.xExpression].op));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 9.0f, program.expressions[layer.xExpression].constant);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.0f, program.expressions[layer.yExpression].constant);
}

void test_layer_alpha_blends_with_background() {
  const std::string source =
      "effect \"alpha\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer base {\n"
      "  use dot\n"
      "  color rgb(200, 0, 0)\n"
      "  x = 4\n"
      "  y = 4\n"
      "}\n"
      "layer veil {\n"
      "  use dot\n"
      "  color rgb(0, 0, 200)\n"
      "  x = 4\n"
      "  y = 4\n"
      "  alpha = 0.5\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  const lamp::Rgb p = frameBuffer.getPixel(4, 4);
  TEST_ASSERT_UINT8_WITHIN(1, 100, p.r);
  TEST_ASSERT_UINT8_WITHIN(1, 100, p.b);
}

void test_layer_alpha_can_vary_per_pixel() {
  std::string rows;
  for (int r = 0; r < 16; ++r) rows += std::string(32, '#') + "\n";
  const std::string source =
      "effect \"alpha_px\"\n"
      "sprite full {\n"
      "  bitmap \"\"\"\n" + rows +
      "  \"\"\"\n"
      "}\n"
      "layer l {\n"
      "  use full\n"
      "  color rgb(200, 200, 200)\n"
      "  alpha = y / 15\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(0, 5).r);
  TEST_ASSERT_UINT8_WITHIN(2, 93, frameBuffer.getPixel(7, 5).r);   // y=7 → 7/15*200 ≈ 93
  TEST_ASSERT_EQUAL_UINT8(200U, frameBuffer.getPixel(15, 5).r);
}

void test_canvas_fade_keeps_trail_between_frames() {
  const std::string source =
      "effect \"trail\"\n"
      "canvas {\n"
      "  fade = 0.5\n"
      "}\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer l {\n"
      "  use dot\n"
      "  color rgb(255, 255, 255)\n"
      "  x = t * 10\n"
      "  y = 2\n"
      "}\n";
  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, compiledProgram, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  context.timeSeconds = 0.0f;
  executor.render(compiledProgram, context, frameBuffer);
  TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(2, 0).r);

  context.timeSeconds = 1.0f;
  executor.render(compiledProgram, context, frameBuffer);
  TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(2, 10).r);  // new position
  TEST_ASSERT_EQUAL_UINT8(128U, frameBuffer.getPixel(2, 0).r);   // faded trail (255 * 128 / 255)

  context.timeSeconds = 2.0f;
  executor.render(compiledProgram, context, frameBuffer);
  TEST_ASSERT_EQUAL_UINT8(64U, frameBuffer.getPixel(2, 0).r);
}

void test_z_order_sorts_layers_before_drawing() {
  const std::string source =
      "effect \"z\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer top_declared_first {\n"
      "  use dot\n"
      "  color rgb(255, 0, 0)\n"
      "  x = 6\n"
      "  y = 6\n"
      "  z = 5\n"
      "}\n"
      "layer bottom_declared_last {\n"
      "  use dot\n"
      "  color rgb(0, 0, 255)\n"
      "  x = 6\n"
      "  y = 6\n"
      "  z = 1\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  const lamp::Rgb p = frameBuffer.getPixel(6, 6);
  TEST_ASSERT_EQUAL_UINT8(255U, p.r);
  TEST_ASSERT_EQUAL_UINT8(0U, p.b);
}

void test_smooth_layer_splits_subpixel_position() {
  const std::string source = wrapDotLayer(
      "  color rgb(200, 0, 0)\n"
      "  x = 5.5\n"
      "  y = 3\n"
      "  smooth = 1\n"
      "  blend = add\n");
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  TEST_ASSERT_UINT8_WITHIN(2, 100, frameBuffer.getPixel(3, 5).r);
  TEST_ASSERT_UINT8_WITHIN(2, 100, frameBuffer.getPixel(3, 6).r);
  TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(3, 4).r);
  TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(3, 7).r);
}

void test_smooth_integer_position_renders_full_pixel() {
  const std::string source = wrapDotLayer(
      "  color rgb(200, 100, 50)\n"
      "  x = 5\n"
      "  y = 3\n"
      "  smooth = 1\n");
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  TEST_ASSERT_EQUAL_UINT8(200U, frameBuffer.getPixel(3, 5).r);
  TEST_ASSERT_EQUAL_UINT8(100U, frameBuffer.getPixel(3, 5).g);
  TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(3, 6).r);
}

void test_comments_and_compact_properties_are_accepted() {
  const std::string source =
      "// Lux allows comments now\n"
      "effect \"comments\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer l { // trailing comment\n"
      "  use dot\n"
      "  color rgb(1, 2, 3) // colour\n"
      "  x=4\n"
      "  y =2\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  TEST_ASSERT_EQUAL_UINT8(3U, frameBuffer.getPixel(2, 4).b);
}

void test_palette_hsv_uses_layer_color_semantics() {
  const std::string source =
      "effect \"pal\"\n"
      "palette p {\n"
      "  G = hsv(120, 1, 1)\n"
      "  R = rgb(255 * 0.5, 0, 0)\n"
      "}\n"
      "sprite bar palette p {\n"
      "  bitmap \"\"\"\n"
      "  GR\n"
      "  \"\"\"\n"
      "}\n"
      "layer l {\n"
      "  use bar\n"
      "  x = 0\n"
      "  y = 0\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(0, 0).r);
  TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(0, 0).g);
  TEST_ASSERT_UINT8_WITHIN(1, 128, frameBuffer.getPixel(0, 1).r);
}

void test_missing_sprite_reports_use_line() {
  const std::string source =
      "effect \"missing\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer l {\n"
      "  use ghost\n"
      "}\n";
  lamp::live::runtime::CompiledProgram compiledProgram;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_FALSE(compileSource(source, compiledProgram, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(8U, diagnostics[0].line);
}

void test_frame_time_relative_to_effect_start() {
  // LiveProgramService::render must count t from activation, not from device uptime.
  lamp::live::runtime::LiveProgramService service;
  std::vector<lamp::live::Diagnostic> diagnostics;
  const std::string source = wrapDotLayer("  color rgb(255, 255, 255)\n  x = t * 10\n  y = 1\n");
  TEST_ASSERT_TRUE(service.runTemporary(source, diagnostics));

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::RuntimeContext runtime;
  runtime.nowMs = 500000;  // 500 s of uptime
  TEST_ASSERT_TRUE(service.render(runtime, frameBuffer));
  TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(1, 0).r);  // t = 0 → x = 0

  runtime.nowMs = 501000;
  TEST_ASSERT_TRUE(service.render(runtime, frameBuffer));
  TEST_ASSERT_EQUAL_UINT8(255U, frameBuffer.getPixel(1, 10).r);  // t = 1 → x = 10
}


void test_common_subexpressions_are_shared() {
  // noise(x, y, 1) appears in two channels but must be evaluated once per pixel.
  const std::string source = wrapDotLayer(
      "  color rgb(noise(x, y, 1) * 255, noise(x, y, 1) * 200, t * 2 + t * 2)\n");
  lamp::live::runtime::CompiledProgram program;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, program, diagnostics));
  int noiseNodes = 0;
  int timeNodes = 0;
  for (const auto& node : program.expressions) {
    if (node.op == lamp::live::runtime::ExpressionOp::kNoise) ++noiseNodes;
    if (node.op == lamp::live::runtime::ExpressionOp::kTime) ++timeNodes;
  }
  TEST_ASSERT_EQUAL_INT(1, noiseNodes);
  TEST_ASSERT_EQUAL_INT(1, timeNodes);
  // Shading lists: x → xNodes, y → yNodes, and {noise, noise*255, noise*200} depend on both.
  TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(program.layers[0].xNodes.size()));
  TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(program.layers[0].yNodes.size()));
  TEST_ASSERT_EQUAL_UINT32(3U, static_cast<uint32_t>(program.layers[0].pixelNodes.size()));
}

void test_shading_nodes_are_split_by_axis() {
  const std::string source = wrapDotLayer(
      "  color hsv(t * 20 + x * 5, 1, 0.5 + 0.5 * sin(y * 0.4 + t))\n");
  lamp::live::runtime::CompiledProgram program;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(source, program, diagnostics));
  const auto& layer = program.layers[0];
  // x, x*5, (t*20 + x*5) depend on x only; y, y*0.4, y*0.4+t, sin(), 0.5*sin(), 0.5+... on y only.
  TEST_ASSERT_EQUAL_UINT32(3U, static_cast<uint32_t>(layer.xNodes.size()));
  TEST_ASSERT_EQUAL_UINT32(6U, static_cast<uint32_t>(layer.yNodes.size()));
  TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(layer.pixelNodes.size()));
}

void test_small_sprite_per_pixel_color_without_axis_cache() {
  // 2×2 sprite → 4 shaded pixels, below the axis-cache threshold.
  const std::string source =
      "effect \"small\"\n"
      "sprite sq {\n"
      "  bitmap \"\"\"\n"
      "  ##\n"
      "  ##\n"
      "  \"\"\"\n"
      "}\n"
      "layer l {\n"
      "  use sq\n"
      "  color rgb(x * 8, y * 16, 0)\n"
      "  x = 3\n"
      "  y = 2\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  TEST_ASSERT_EQUAL_UINT8(24U, frameBuffer.getPixel(2, 3).r);
  TEST_ASSERT_EQUAL_UINT8(32U, frameBuffer.getPixel(2, 3).g);
  TEST_ASSERT_EQUAL_UINT8(32U, frameBuffer.getPixel(3, 4).r);
  TEST_ASSERT_EQUAL_UINT8(48U, frameBuffer.getPixel(3, 4).g);
}

void test_axis_cache_matches_direct_evaluation_for_scaled_sprite() {
  // A 2×1 sprite scaled ×8 covers 128 pixels → axis cache path; compare with formula.
  const std::string source =
      "effect \"scaled\"\n"
      "sprite bar {\n"
      "  bitmap \"\"\"\n"
      "  ##\n"
      "  \"\"\"\n"
      "}\n"
      "layer l {\n"
      "  use bar\n"
      "  color rgb(x * 7, y * 15, (x + y) * 3)\n"
      "  x = 4\n"
      "  y = 2\n"
      "  scale = 8\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  for (int y = 2; y < 10; y += 3) {
    for (int x = 4; x < 20; x += 5) {
      const lamp::Rgb p = frameBuffer.getPixel(y, x);
      TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(x * 7), p.r);
      TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(y * 15), p.g);
      TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>((x + y) * 3), p.b);
    }
  }
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_executor_projects_sprite_bitmap_to_framebuffer);
  RUN_TEST(test_executor_applies_layer_order_last_layer_wins);
  RUN_TEST(test_executor_applies_animated_x_y_and_scale);
  RUN_TEST(test_executor_uses_sensor_function_stubs);
  RUN_TEST(test_executor_evaluates_modulo_operator);
  RUN_TEST(test_compiler_reports_line_number_in_expression_error);
  RUN_TEST(test_executor_rotates_sprite_around_its_center);
  RUN_TEST(test_executor_add_blend_accumulates_color);
  RUN_TEST(test_executor_multiply_blend_modulates_existing_color);
  RUN_TEST(test_compiler_rejects_unknown_blend_mode_with_line_number);
  RUN_TEST(test_executor_renders_text_as_sprite);
  RUN_TEST(test_expression_at_depth_limit_succeeds);
  RUN_TEST(test_deeply_nested_expression_is_rejected_with_diagnostic);
  RUN_TEST(test_executor_renders_correct_sprite_frame);
  RUN_TEST(test_executor_frame_expression_modulo);
  RUN_TEST(test_executor_for_loop_unrolls_layers);
  RUN_TEST(test_executor_single_frame_sprite_still_works);
  RUN_TEST(test_executor_frame_index_bounded);
  RUN_TEST(test_executor_max_unrolled_layers_enforced);
  RUN_TEST(test_for_loop_accepts_lte_operator);
  RUN_TEST(test_for_loop_variable_can_share_letters_with_functions);
  RUN_TEST(test_for_loop_counts_down_with_negative_step);
  RUN_TEST(test_for_loop_zero_step_is_rejected);
  RUN_TEST(test_new_math_functions_and_or_operator);
  RUN_TEST(test_tri_ease_and_constants);
  RUN_TEST(test_dist_wraps_around_cylinder);
  RUN_TEST(test_noise_stays_in_unit_range_and_is_smooth);
  RUN_TEST(test_fast_sin_matches_libm);
  RUN_TEST(test_pixel_variables_follow_layer_axes);
  RUN_TEST(test_hoisted_evaluation_matches_direct_formula);
  RUN_TEST(test_compiler_marks_per_pixel_nodes_only_when_needed);
  RUN_TEST(test_constant_folding_collapses_pure_subtrees);
  RUN_TEST(test_layer_alpha_blends_with_background);
  RUN_TEST(test_layer_alpha_can_vary_per_pixel);
  RUN_TEST(test_canvas_fade_keeps_trail_between_frames);
  RUN_TEST(test_z_order_sorts_layers_before_drawing);
  RUN_TEST(test_smooth_layer_splits_subpixel_position);
  RUN_TEST(test_smooth_integer_position_renders_full_pixel);
  RUN_TEST(test_comments_and_compact_properties_are_accepted);
  RUN_TEST(test_palette_hsv_uses_layer_color_semantics);
  RUN_TEST(test_missing_sprite_reports_use_line);
  RUN_TEST(test_frame_time_relative_to_effect_start);
  RUN_TEST(test_common_subexpressions_are_shared);
  RUN_TEST(test_shading_nodes_are_split_by_axis);
  RUN_TEST(test_small_sprite_per_pixel_color_without_axis_cache);
  RUN_TEST(test_axis_cache_matches_direct_evaluation_for_scaled_sprite);
  return UNITY_END();
}