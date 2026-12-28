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
#include "../support/AllocationLimit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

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

void test_executor_draws_a_loop_layer_on_every_pass() {
  const std::string source =
      "effect \"passes\"\n"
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

  // The body is kept once, however many times it is drawn.
  TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(compiledProgram.layers.size()));
  TEST_ASSERT_EQUAL_INT(3, compiledProgram.layers[0].passes);

  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  executor.render(compiledProgram, context, frameBuffer);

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

void test_executor_max_drawn_layers_enforced() {
  // Create a for-loop that exceeds kMaxDrawnLayers (128)
  std::string source =
      "effect \"overflow\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "for i = 0; i < 129; i = i + 1 {\n"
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

std::string replaceAll(std::string text, const std::string& from, const std::string& to) {
  for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) {
    text.replace(at, from.size(), to);
  }
  return text;
}

void test_loop_draws_what_the_same_layers_written_out_draw() {
  const std::string head =
      "effect \"twins\"\n"
      "palette warm {\n"
      "  r = rgb(250, 40, 10)\n"
      "}\n"
      "sprite face palette warm {\n"
      "  frame a {\n"
      "    bitmap \"\"\"\n"
      "    r#\n"
      "    .#\n"
      "    \"\"\"\n"
      "  }\n"
      "  frame b {\n"
      "    bitmap \"\"\"\n"
      "    #r#\n"
      "    \"\"\"\n"
      "  }\n"
      "}\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n";
  // Everything a layer has, each property its own way through the compiler.
  const std::string bodies[] = {
      "layer moves@ {\n"
      "  use face\n"
      "  color hsv(@ * 40 + t * 20, 1, 0.5 + @ * 0.1)\n"
      "  x = @ * 7 + 3 * sin(t + @)\n"
      "  y = 4 + 3 * cos(t * 2 + @ * 0.7)\n"
      "  scale = 1 + @ % 2\n"
      "  rotation = @ * 0.4 + t\n"
      "  frame = floor(t * 3) + @\n"
      "  alpha = 1 - @ * 0.15\n"
      "  visible = step(0.3, fract(t * 0.5 + @ * 0.2))\n"
      "  z = 3 - @\n"
      "  smooth = @ % 2\n"
      "}\n",
      "layer glows@ {\n"
      "  use dot\n"
      "  scale = 32\n"
      "  color hsv(x * 5 + @ * 90, 1, noise(x * 0.3 + @, y * 0.3, t))\n"
      "  alpha = max(0, 1 - dist(x, y, @ * 8 + t, 8) / (3 + @))\n"
      "  blend = add\n"
      "  z = @\n"
      "}\n",
      // Two layers of one height: the second pass lies over both layers of the first.
      "layer bases@ {\n"
      "  use face\n"
      "  color rgb(200, 0, 0)\n"
      "  x = @\n"
      "}\n"
      "layer tips@ {\n"
      "  use dot\n"
      "  color rgb(0, 200, 0)\n"
      "  x = @ + 1\n"
      "}\n",
  };
  for (const std::string& body : bodies) {
    const std::string loop = head + "for k = 0; k < 4; k = k + 1 {\n" + replaceAll(replaceAll(body, "s@ {", "s {"), "@", "k") + "}\n";
    std::string written = head;
    for (int pass = 0; pass < 4; ++pass) written += replaceAll(body, "@", std::to_string(pass));
    for (const float t : {0.0f, 1.37f, 12.71f}) {
      lamp::MatrixLayout layout;
      lamp::FrameBuffer looped(layout);
      lamp::FrameBuffer expected(layout);
      renderOnce(loop, looped, t);
      renderOnce(written, expected, t);
      for (int16_t y = 0; y < 16; ++y) {
        for (int16_t x = 0; x < 32; ++x) {
          const lamp::Rgb a = expected.getPixel(y, x);
          const lamp::Rgb b = looped.getPixel(y, x);
          TEST_ASSERT_EQUAL_HEX32((a.r << 16) | (a.g << 8) | a.b, (b.r << 16) | (b.g << 8) | b.b);
        }
      }
    }
  }
}

void test_a_loop_lies_between_the_layers_it_is_written_between() {
  const std::string source =
      "effect \"evening\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "layer sky {\n"
      "  use dot\n"
      "  color rgb(0, 0, 90)\n"
      "  scale = 32\n"
      "}\n"
      "for k = 0; k < 2; k = k + 1 {\n"
      "  layer star {\n"
      "    use dot\n"
      "    color rgb(250, 240, 200)\n"
      "    x = k * 4\n"
      "  }\n"
      "}\n"
      "layer hill {\n"
      "  use dot\n"
      "  color rgb(0, 80, 0)\n"
      "  x = 4\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);

  TEST_ASSERT_EQUAL_UINT8(250, frameBuffer.getPixel(0, 0).r);
  TEST_ASSERT_EQUAL_UINT8(80, frameBuffer.getPixel(0, 4).g);
  TEST_ASSERT_EQUAL_UINT8(90, frameBuffer.getPixel(0, 8).b);
}

void test_random_in_a_loop_is_thrown_on_every_pass() {
  const std::string source =
      "effect \"dice\"\n"
      "sprite dot {\n"
      "  bitmap \"\"\"\n"
      "  #\n"
      "  \"\"\"\n"
      "}\n"
      "for k = 0; k < 40; k = k + 1 {\n"
      "  layer spark {\n"
      "    use dot\n"
      "    x = randf(32)\n"
      "    y = random(16)\n"
      "  }\n"
      "}\n";
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  int lit = 0;
  for (int16_t y = 0; y < 16; ++y) {
    for (int16_t x = 0; x < 32; ++x) lit += frameBuffer.getPixel(y, x).r > 0 ? 1 : 0;
  }
  TEST_ASSERT_GREATER_THAN_INT(20, lit);
}

void test_program_beyond_the_memory_of_the_lamp_is_refused() {
  const std::string dot = "sprite dot {\n  bitmap \"\"\"\n  #\n  \"\"\"\n}\n";
  std::string heavy = "effect \"heavy\"\n" + dot;
  for (int layer = 0; layer < 120; ++layer) {
    heavy += "layer l" + std::to_string(layer) + " {\n  use dot\n  x = 0";
    for (int term = 0; term < 6; ++term) heavy += " + t * " + std::to_string(layer * 10 + term) + ".5";
    heavy += "\n}\n";
  }
  lamp::live::runtime::CompiledProgram program;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_FALSE(compileSource(heavy, program, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(diagnostics.size()));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(diagnostics[0].message.find("слишком сложный")));

  // Two frames of 600 cells each, but one is a row and the other a column: 720 000 together.
  std::string column;
  for (int row = 0; row < 600; ++row) column += "    #\n";
  const std::string cross = "effect \"cross\"\nsprite big {\n  frame a {\n    bitmap \"\"\"\n    " + std::string(600, '#') +
                            "\n    \"\"\"\n  }\n  frame b {\n    bitmap \"\"\"\n" + column +
                            "    \"\"\"\n  }\n}\nlayer l {\n  use big\n}\n";
  diagnostics.clear();
  TEST_ASSERT_FALSE(compileSource(cross, program, diagnostics));
  TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(diagnostics.size()));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(diagnostics[0].message.find("не помещаются")));

  const std::string words = "effect \"words\"\ntext line \"" + std::string(900, 'A') + "\"\nlayer l {\n  use line\n}\n";
  diagnostics.clear();
  TEST_ASSERT_FALSE(compileSource(words, program, diagnostics));
  TEST_ASSERT_NOT_EQUAL(-1, static_cast<int>(diagnostics[0].message.find("не помещаются")));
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
  TEST_ASSERT_EQUAL_INT(3, compiledProgram.layers[0].passes);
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
  TEST_ASSERT_EQUAL_INT(3, compiledProgram.layers[0].passes);
  TEST_ASSERT_EQUAL_INT32(3, compiledProgram.layers[0].loopStart);
  TEST_ASSERT_EQUAL_INT32(-1, compiledProgram.layers[0].loopStep);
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

// ─── Fixed-point evaluation ──────────────────────────────────────────────────

std::string fullScreenSource(const std::string& colorLine, const std::string& alphaLine) {
  std::string rows;
  for (int r = 0; r < 16; ++r) rows += std::string(32, '#') + "\n";
  return "effect \"fixed\"\n"
         "sprite full {\n"
         "  bitmap \"\"\"\n" + rows +
         "  \"\"\"\n"
         "}\n"
         "layer l {\n"
         "  use full\n"
         "  color " + colorLine + "\n" +
         (alphaLine.empty() ? std::string() : "  alpha = " + alphaLine + "\n") +
         "}\n";
}

// Reference: the whole node list evaluated in float for one pixel, composited over black
// exactly like paintCell() does for a normal-blend layer.
lamp::Rgb referencePixel(const lamp::live::runtime::CompiledProgram& program, float t, int x, int y) {
  using namespace lamp::live::runtime;
  const CompiledLayer& layer = program.layers[0];
  std::vector<float> values(program.expressions.size(), 0.0f);
  PixelContext context;
  context.timeSeconds = t;
  context.x = static_cast<float>(x);
  context.y = static_cast<float>(y);
  context.nx = static_cast<float>(x) / 32.0f;
  context.ny = static_cast<float>(y) / 15.0f;
  for (size_t i = 0; i < program.expressions.size(); ++i) {
    values[i] = evaluateOp(program.expressions[i], values.data(), context, []() { return 0U; });
  }
  const lamp::Rgb source = resolveColor(layer.color, values.data());
  float alpha = 1.0f;
  if (layer.alphaExpression >= 0) alpha = clampFloat(values[static_cast<size_t>(layer.alphaExpression)], 0.0f, 1.0f);
  const int alpha256 = static_cast<int>(alpha * 256.0f + 0.5f);
  return lamp::Rgb{static_cast<uint8_t>((source.r * alpha256) / 256), static_cast<uint8_t>((source.g * alpha256) / 256),
                   static_cast<uint8_t>((source.b * alpha256) / 256)};
}

// Renders a full-screen layer through the executor (fixed point) and compares every pixel
// with the float reference.
void expectFixedMatchesFloat(const std::string& colorLine, const std::string& alphaLine, float t, int tolerance) {
  const std::string source = fullScreenSource(colorLine, alphaLine);
  lamp::live::runtime::CompiledProgram program;
  std::vector<lamp::live::Diagnostic> diagnostics;
  if (!compileSource(source, program, diagnostics)) {
    TEST_FAIL_MESSAGE(("compile failed: " + colorLine + " | " + diagnostics[0].message).c_str());
  }
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  lamp::live::runtime::Executor executor;
  lamp::live::runtime::ExecutionContext context;
  context.timeSeconds = t;
  executor.render(program, context, frameBuffer);

  int worst = 0;
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 32; ++x) {
      const lamp::Rgb expected = referencePixel(program, t, x, y);
      const lamp::Rgb actual = frameBuffer.getPixel(y, x);
      worst = std::max({worst, std::abs(expected.r - actual.r), std::abs(expected.g - actual.g),
                        std::abs(expected.b - actual.b)});
    }
  }
  char message[256];
  std::snprintf(message, sizeof(message), "max channel error %d > %d for %s", worst, tolerance, colorLine.c_str());
  TEST_ASSERT_TRUE_MESSAGE(worst <= tolerance, message);
}

void test_fixed_sin_cos_match_libm() {
  using namespace lamp::live::runtime;
  for (int i = -200; i < 200; ++i) {
    const float angle = static_cast<float>(i) * 0.137f;
    TEST_ASSERT_FLOAT_WITHIN(0.002f, std::sin(angle), fromFixed(sinFixed(toFixed(angle))));
    TEST_ASSERT_FLOAT_WITHIN(0.002f, std::cos(angle), fromFixed(cosFixed(toFixed(angle))));
  }
  // Large arguments: the phase is computed with a 64-bit product, no precision cliff.
  TEST_ASSERT_FLOAT_WITHIN(0.002f, std::sin(12345.5), fromFixed(sinFixed(toFixed(12345.5f))));
  TEST_ASSERT_FLOAT_WITHIN(0.002f, std::sin(-400000.25), fromFixed(sinFixed(toFixed(-400000.25f))));
  TEST_ASSERT_EQUAL_INT32(0, sinFixed(0));
  TEST_ASSERT_EQUAL_INT32(kFixedOne, cosFixed(0));
}

void test_fixed_noise_dist_sqrt_match_float() {
  using namespace lamp::live::runtime;
  for (int i = 0; i < 300; ++i) {
    const float x = static_cast<float>(i) * 0.173f - 20.0f;
    const float y = static_cast<float>(i) * 0.061f;
    const float z = 1.7f + static_cast<float>(i % 7) * 0.5f;
    const float expected = valueNoise(x, y, z);
    const float actual = fromFixed(valueNoiseFixed(toFixed(x), toFixed(y), toFixed(z)));
    TEST_ASSERT_FLOAT_WITHIN(0.004f, expected, actual);
    TEST_ASSERT_TRUE(actual >= 0.0f && actual <= 1.0f);
  }
  TEST_ASSERT_EQUAL_INT32(kFixedOne, canvasDistanceFixed(toFixed(31.0f), 0, 0, 0));
  TEST_ASSERT_FLOAT_WITHIN(0.002f, canvasDistance(3.5f, 2.0f, 10.0f, 7.0f),
                           fromFixed(canvasDistanceFixed(toFixed(3.5f), toFixed(2.0f), toFixed(10.0f), toFixed(7.0f))));
  TEST_ASSERT_FLOAT_WITHIN(0.002f, canvasDistance(30.0f, 15.0f, 2.0f, 0.0f),
                           fromFixed(canvasDistanceFixed(toFixed(30.0f), toFixed(15.0f), toFixed(2.0f), 0)));
  TEST_ASSERT_EQUAL_INT32(4 * kFixedOne, sqrtFixed(16 * kFixedOne));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, std::sqrt(2.0f), fromFixed(sqrtFixed(2 * kFixedOne)));
  TEST_ASSERT_FLOAT_WITHIN(0.5f, std::sqrt(400000.0f), fromFixed(sqrtFixed(toFixed(400000.0f))));
  TEST_ASSERT_EQUAL_INT32(0, sqrtFixed(-5 * kFixedOne));
}

void test_fixed_arithmetic_saturates_instead_of_wrapping() {
  using namespace lamp::live::runtime;
  TEST_ASSERT_EQUAL_INT32(kFixedMax, mulFixed(toFixed(500000.0f), toFixed(10.0f)));
  TEST_ASSERT_EQUAL_INT32(kFixedMin, mulFixed(toFixed(-500000.0f), toFixed(10.0f)));
  TEST_ASSERT_EQUAL_INT32(kFixedMax, addFixed(kFixedMax, kFixedOne));
  TEST_ASSERT_EQUAL_INT32(kFixedMin, subFixed(kFixedMin, kFixedOne));
  TEST_ASSERT_EQUAL_INT32(kFixedMax, negFixed(kFixedMin));
  TEST_ASSERT_EQUAL_INT32(kFixedMax, toFixed(1.0e9f));
  TEST_ASSERT_EQUAL_INT32(kFixedMin, toFixed(-1.0e9f));
  TEST_ASSERT_EQUAL_INT32(0, divFixed(5 * kFixedOne, 0));
  TEST_ASSERT_EQUAL_INT32(kFixedMax, divFixed(toFixed(400000.0f), toFixed(0.001f)));
  TEST_ASSERT_EQUAL_INT32(toFixed(2.5f), divFixed(5 * kFixedOne, 2 * kFixedOne));
  TEST_ASSERT_EQUAL_INT32(toFixed(0.0625f), powFixed(toFixed(0.5f), 4 * kFixedOne));
  TEST_ASSERT_EQUAL_INT32(kFixedOne, powFixed(toFixed(7.0f), 0));
  TEST_ASSERT_FLOAT_WITHIN(0.002f, std::pow(0.3f, 2.5f), fromFixed(powFixed(toFixed(0.3f), toFixed(2.5f))));
  TEST_ASSERT_EQUAL_INT32(toFixed(-1.0f), floorFixed(toFixed(-0.25f)));
  TEST_ASSERT_EQUAL_INT32(toFixed(0.75f), fractFixed(toFixed(-0.25f)));
}

void test_fixed_evaluator_matches_float_evaluator() {
  const float t = 2.3f;
  // Trigonometry, hsv hue wrap, t × k crossing the float→fixed boundary (plasma).
  expectFixedMatchesFloat(
      "hsv(sin(nx * pi * 4 + t) * 30 + cos(ny * 6 + t * 0.7) * 30 + t * 20, 1, 0.5 + 0.5 * sin(nx * pi * 2 + ny * 4 + t))",
      "", t, 2);
  // Noise on both axes, noise on the circumference, cylinder distance.
  expectFixedMatchesFloat(
      "rgb(noise(x * 0.2, y * 0.25, t * 0.5) * 255, noise(2.2 * cos(nx * 2 * pi), 2.2 * sin(nx * 2 * pi), y * 0.32 - t * 2.4) * 255, dist(x, y, 16 + 5 * sin(t * 0.3), 8) * 8)",
      "", t, 2);
  // Shaping functions: pow of tri of dist, ease/fract, smoothstep, step, mix as per-pixel alpha.
  expectFixedMatchesFloat(
      "rgb(pow(tri(dist(x, y, 16, 8) * 0.11 - t * 0.7), 5) * 255, ease(fract(x * 0.1 + t)) * 255, smoothstep(2, 12, y) * 255)",
      "clamp(mix(0.2, 1, ny), 0, 1) * step(0.5, fract(x * 0.37))", t, 2);
  // Integer-ish math: floor, modulo (negative numerators), abs, sqrt, division, min/max.
  expectFixedMatchesFloat(
      "rgb(floor(x / 3) * 20 + ((x - 20) % 7) * 10 + 128, abs(y - 8) * 10 + max(x, y) * 4, sqrt(x * y) * 10 + 255 * y / (x + 1) / 4 + min(x, 10))",
      "", t, 2);
  // Comparisons and logic, if(), negative hue, non-integer pow (float fallback) and pow(v, 0.5).
  expectFixedMatchesFloat(
      "hsv(-x * 10 - t * 50 + if(x > 15, 90, 0), 0.5 + 0.5 * ny, (x >= 8 && y < 8) * 0.5 + (x == y || !(y > 3)) * 0.5)",
      "0.3 + 0.35 * pow(ny, 2.5) + 0.35 * pow(nx, 0.5)", t, 2);
  // The same kind of expression much later: t × k has outgrown the fixed range, periods take over.
  expectFixedMatchesFloat("hsv(t * 20 + x * 5, 1, 0.5 + 0.5 * tri(t * 0.25 + x * 0.37))", "", 20000.0f, 2);
}

void test_boundary_nodes_carry_consumer_period() {
  using namespace lamp::live::runtime;
  const auto findBoundary = [](const CompiledProgram& program, ExpressionOp op,
                               float constantChild) -> const ExpressionNode* {
    for (const ExpressionNode& node : program.expressions) {
      if (node.op != op || !node.boundary) continue;
      if (op == ExpressionOp::kMultiply) {
        const float k = program.expressions[static_cast<size_t>(node.children[1])].constant;
        if (std::fabs(k - constantChild) > 1e-6f) continue;
      }
      return &node;
    }
    return nullptr;
  };

  CompiledProgram program;
  std::vector<lamp::live::Diagnostic> diagnostics;
  TEST_ASSERT_TRUE(compileSource(fullScreenSource("hsv(t * 20 + x * 5, 1, 1)", ""), program, diagnostics));
  const ExpressionNode* hueTerm = findBoundary(program, ExpressionOp::kMultiply, 20.0f);
  TEST_ASSERT_NOT_NULL(hueTerm);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 360.0f, hueTerm->modulus);

  CompiledProgram program2;
  TEST_ASSERT_TRUE(compileSource(
      fullScreenSource("rgb(sin(nx * 2 + t) * 255, fract(t * 0.5 + nx) * 255, noise(x, y, t * 2.4) * 255)", ""),
      program2, diagnostics));
  const ExpressionNode* time = findBoundary(program2, ExpressionOp::kTime, 0.0f);
  TEST_ASSERT_NOT_NULL(time);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, kTwoPi, time->modulus);
  const ExpressionNode* fractTerm = findBoundary(program2, ExpressionOp::kMultiply, 0.5f);
  TEST_ASSERT_NOT_NULL(fractTerm);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, fractTerm->modulus);
  const ExpressionNode* noiseTerm = findBoundary(program2, ExpressionOp::kMultiply, 2.4f);
  TEST_ASSERT_NOT_NULL(noiseTerm);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, kNoiseLatticePeriod, noiseTerm->modulus);

  // sin((t + x) * 0.5): the period propagates through the per-pixel multiply as 2π / 0.5.
  CompiledProgram program3;
  TEST_ASSERT_TRUE(compileSource(fullScreenSource("rgb(sin((t + x) * 0.5) * 255, 0, 0)", ""), program3, diagnostics));
  const ExpressionNode* time3 = findBoundary(program3, ExpressionOp::kTime, 0.0f);
  TEST_ASSERT_NOT_NULL(time3);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f * kTwoPi, time3->modulus);

  // step(t, x) is not periodic in t: no reduction, the value saturates instead.
  CompiledProgram program4;
  TEST_ASSERT_TRUE(compileSource(fullScreenSource("rgb(step(t, x) * 255, 0, 0)", ""), program4, diagnostics));
  const ExpressionNode* time4 = findBoundary(program4, ExpressionOp::kTime, 0.0f);
  TEST_ASSERT_NOT_NULL(time4);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, time4->modulus);

  // A layer without per-pixel shading has no boundary nodes at all.
  CompiledProgram program5;
  TEST_ASSERT_TRUE(compileSource(wrapDotLayer("  color hsv(t * 20, 1, 1)\n  x = 1\n  y = 1\n"), program5, diagnostics));
  for (const ExpressionNode& node : program5.expressions) TEST_ASSERT_FALSE(node.boundary);
}

void test_long_running_time_keeps_per_pixel_hue_exact() {
  // t = 100000 s: t * 20 = 2 000 000 is far outside Q20.12, but hue is periodic in 360.
  const float t = 100000.0f;
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(fullScreenSource("hsv(t * 20 + x * 5, 1, 1)", ""), frameBuffer, t);
  for (int x = 0; x < 32; x += 3) {
    const float hue = std::fmod(t * 20.0f + static_cast<float>(x) * 5.0f, 360.0f);
    const lamp::Rgb expected = lamp::live::runtime::hsvToRgb(hue, 1.0f, 1.0f);
    const lamp::Rgb actual = frameBuffer.getPixel(4, x);
    TEST_ASSERT_UINT8_WITHIN(2, expected.r, actual.r);
    TEST_ASSERT_UINT8_WITHIN(2, expected.g, actual.g);
    TEST_ASSERT_UINT8_WITHIN(2, expected.b, actual.b);
  }
}

void test_smooth_layer_takes_memory_only_around_its_sprite() {
  const std::string source = wrapDotLayer(
      "  color rgb(200, 0, 0)\n"
      "  x = 5.5\n"
      "  y = 3.25\n"
      "  scale = 3\n"
      "  smooth = 1\n");
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  const testheap::Limit unlimited(static_cast<size_t>(-2));
  renderOnce(source, frameBuffer);
  // A dot three pixels wide touches at most five columns and five rows.
  TEST_ASSERT_TRUE(testheap::largest > 0);
  TEST_ASSERT_TRUE(testheap::largest <= 25U * 5U * sizeof(float));
  // The upper-left corner covers half the column and three quarters of the row.
  TEST_ASSERT_UINT8_WITHIN(2, 75, frameBuffer.getPixel(3, 5).r);
  TEST_ASSERT_EQUAL_UINT8(200U, frameBuffer.getPixel(4, 6).r);
}

void test_smooth_layer_without_memory_lies_on_whole_pixels() {
  const std::string source = wrapDotLayer(
      "  color rgb(200, 0, 0)\n"
      "  x = 5.4\n"
      "  y = 3\n"
      "  smooth = 1\n");
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  {
    const testheap::Limit noRoom(0);
    renderOnce(source, frameBuffer);
    TEST_ASSERT_TRUE(testheap::refused > 0);
  }
  TEST_ASSERT_EQUAL_UINT8(200U, frameBuffer.getPixel(3, 5).r);
  TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(3, 6).r);
}

void test_smooth_layer_crosses_the_seam_of_a_round_canvas() {
  const std::string source = wrapDotLayer(
      "  color rgb(200, 0, 0)\n"
      "  x = -0.5\n"
      "  y = 3\n"
      "  smooth = 1\n"
      "  blend = add\n");
  lamp::MatrixLayout layout;
  lamp::FrameBuffer frameBuffer(layout);
  renderOnce(source, frameBuffer);
  TEST_ASSERT_UINT8_WITHIN(2, 100, frameBuffer.getPixel(3, 31).r);
  TEST_ASSERT_UINT8_WITHIN(2, 100, frameBuffer.getPixel(3, 0).r);
  TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(3, 1).r);
  TEST_ASSERT_EQUAL_UINT8(0U, frameBuffer.getPixel(3, 30).r);
}

void test_per_pixel_colour_without_room_for_tables_is_the_same_picture() {
  const std::string source = wrapDotLayer(
      "  color rgb(x * 7, y * 13, (x + y) * 3)\n"
      "  scale = 32\n");
  lamp::MatrixLayout layout;
  lamp::FrameBuffer cached(layout);
  renderOnce(source, cached);
  lamp::FrameBuffer direct(layout);
  {
    const testheap::Limit noRoom(0);
    renderOnce(source, direct);
    TEST_ASSERT_TRUE(testheap::refused > 0);
  }
  for (int16_t row = 0; row < 16; ++row) {
    for (int16_t column = 0; column < 32; ++column) {
      TEST_ASSERT_EQUAL_UINT8(cached.getPixel(row, column).r, direct.getPixel(row, column).r);
      TEST_ASSERT_EQUAL_UINT8(cached.getPixel(row, column).g, direct.getPixel(row, column).g);
      TEST_ASSERT_EQUAL_UINT8(cached.getPixel(row, column).b, direct.getPixel(row, column).b);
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
  RUN_TEST(test_executor_draws_a_loop_layer_on_every_pass);
  RUN_TEST(test_loop_draws_what_the_same_layers_written_out_draw);
  RUN_TEST(test_a_loop_lies_between_the_layers_it_is_written_between);
  RUN_TEST(test_random_in_a_loop_is_thrown_on_every_pass);
  RUN_TEST(test_program_beyond_the_memory_of_the_lamp_is_refused);
  RUN_TEST(test_executor_single_frame_sprite_still_works);
  RUN_TEST(test_executor_frame_index_bounded);
  RUN_TEST(test_executor_max_drawn_layers_enforced);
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
  RUN_TEST(test_fixed_sin_cos_match_libm);
  RUN_TEST(test_fixed_noise_dist_sqrt_match_float);
  RUN_TEST(test_fixed_arithmetic_saturates_instead_of_wrapping);
  RUN_TEST(test_fixed_evaluator_matches_float_evaluator);
  RUN_TEST(test_boundary_nodes_carry_consumer_period);
  RUN_TEST(test_long_running_time_keeps_per_pixel_hue_exact);
  RUN_TEST(test_smooth_layer_takes_memory_only_around_its_sprite);
  RUN_TEST(test_smooth_layer_without_memory_lies_on_whole_pixels);
  RUN_TEST(test_smooth_layer_crosses_the_seam_of_a_round_canvas);
  RUN_TEST(test_per_pixel_colour_without_room_for_tables_is_the_same_picture);
  return UNITY_END();
}