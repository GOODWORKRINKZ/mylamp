#pragma once

#include <stdint.h>

#include <string>
#include <vector>

#include "FrameBuffer.h"

namespace lamp::live::runtime {

enum class ExpressionOp : uint8_t {
  // Leaves
  kConstant,
  kTime,
  kDeltaTime,
  kTemperature,
  kHumidity,
  kCoordX,
  kCoordY,
  kCoordNx,
  kCoordNy,
  kLoop,  // the variable of `for`
  // Arithmetic
  kAdd,
  kSubtract,
  kMultiply,
  kDivide,
  kModulo,
  kNegate,
  // Math
  kSin,
  kCos,
  kAbs,
  kMin,
  kMax,
  kClamp,
  kMix,
  kSmoothstep,
  kFloor,
  kFract,
  kSqrt,
  kPow,
  kStep,
  kTri,
  kEase,
  kNoise,
  kDist,
  // Random
  kRandom,
  kRandf,
  // Logic
  kGt,
  kLt,
  kGte,
  kLte,
  kEq,
  kNeq,
  kAnd,
  kOr,
  kNot,
  kIf,
};

// What a program may cost. Memory: the lamp has some 140 KB free, the picture on it and the
// one being compiled live side by side, and an allocation that fails restarts the lamp.
// Time: every node is evaluated and every layer is drawn on every frame.
static constexpr int16_t kMaxDrawnLayers = 128;  // a layer inside `for` counts once per pass
static constexpr size_t kMaxExpressionNodes = 1024;
static constexpr size_t kMaxSpriteCells = 16384;  // 32 pictures over the whole lamp

// What a node's value depends on besides frame-level state (t, sensors, ...).
enum : uint8_t {
  kDepNone = 0,
  kDepX = 1,       // x / nx
  kDepY = 2,       // y / ny
  kDepRandom = 4,  // random() — different for every evaluation
  kDepLoop = 8,    // the variable of `for` — different on every pass
  kDepPixel = kDepX | kDepY | kDepRandom,
};

struct ExpressionNode {
  ExpressionOp op = ExpressionOp::kConstant;
  // True when the value depends on the pixel being shaded (x, y, nx, ny, random()).
  // Nodes without this flag are evaluated once per frame (in float); nodes with it are
  // evaluated per pixel / column / row in Q20.12 fixed point.
  bool perPixel = false;
  // Frame-level node whose value is read by fixed-point (per-pixel) evaluation: the
  // executor converts it to fixed point once per frame.
  bool boundary = false;
  // Bit set of kDep* flags. Nodes that depend on only one axis are evaluated once per
  // column/row instead of once per pixel.
  uint8_t deps = kDepNone;
  float constant = 0.0f;
  // `constant` in Q20.12, filled by the compiler.
  int32_t fixedConstant = 0;
  // For boundary nodes: period (> 0) all fixed-point consumers are invariant under
  // (2π for sin/cos, 1 for fract/tri, 360 for an hsv hue, ...). The executor reduces the
  // float value modulo this period before converting it, so expressions such as
  // t * 20 + x * 5 keep working long after t * 20 has outgrown the fixed range.
  // 0 means no such period is known and the value saturates at ±524288.
  float modulus = 0.0f;
  int16_t children[4] = {-1, -1, -1, -1};
};

enum class ColorModel : uint8_t {
  kRgb,
  kHsv,
};

enum class BlendMode : uint8_t {
  kNormal,
  kAdd,
  kMultiply,
  kScreen,
};

struct CompiledClockConfig {
  bool enabled = true;
  int16_t zExpression = -1;
  BlendMode blendMode = BlendMode::kNormal;
  int16_t alphaExpression = -1;
};

struct CompiledCanvasConfig {
  // -1 → clear the canvas every frame; otherwise multiply the previous frame by fade (0..1).
  int16_t fadeExpression = -1;
};

struct CompiledColor {
  ColorModel model = ColorModel::kRgb;
  int16_t channels[3] = {-1, -1, -1};
};

// What one byte of a sprite says: nothing here, the colour of the layer, or a colour of
// the sprite's own palette, counted from kFirstPaletteCell.
enum : uint8_t {
  kEmptyCell = 0,
  kLayerColorCell = 1,
  kFirstPaletteCell = 2,
};

struct CompiledSprite {
  std::string name;
  int16_t width = 0;
  int16_t height = 0;
  int16_t frameCount = 1;
  // Row by row, frame after frame: width × height bytes in each.
  std::vector<uint8_t> cells;
  std::vector<lamp::Rgb> palette;

  const uint8_t* frame(int index) const {
    return cells.data() + static_cast<size_t>(index) * static_cast<size_t>(width) * static_cast<size_t>(height);
  }
};

struct CompiledLayer {
  std::string name;
  uint16_t spriteIndex = 0;
  // A layer inside `for` is kept once and drawn `passes` times; the variable of the loop is
  // loopStart + pass × loopStep.
  int16_t passes = 1;
  int32_t loopStart = 0;
  int32_t loopStep = 0;
  // The first layer of a loop: how many of them there are. They are drawn together, pass by pass.
  uint16_t loopLayers = 1;
  CompiledColor color;
  int16_t xExpression = -1;
  int16_t yExpression = -1;
  int16_t scaleExpression = -1;
  int16_t rotationExpression = -1;
  BlendMode blendMode = BlendMode::kNormal;
  int16_t visibleExpression = -1;
  int16_t frameExpression = -1;
  int16_t zExpression = -1;
  int16_t alphaExpression = -1;
  int16_t smoothExpression = -1;
  // Nodes (ascending) with a new value on every pass of the loop: those that decide whether
  // and in what order the pass is drawn, and those that the drawing reads.
  std::vector<int16_t> orderNodes;
  std::vector<int16_t> passNodes;
  // Expression nodes (ascending) feeding color/alpha that depend on the shaded pixel:
  // xNodes depend on x only, yNodes on y only, pixelNodes on both (or on random()).
  // All three are empty when the layer color/alpha are uniform across the sprite.
  std::vector<int16_t> xNodes;
  std::vector<int16_t> yNodes;
  std::vector<int16_t> pixelNodes;

  bool hasPerPixelShading() const {
    return !xNodes.empty() || !yNodes.empty() || !pixelNodes.empty();
  }
};

struct CompiledProgram {
  std::string effectName;
  std::vector<CompiledSprite> sprites;
  std::vector<ExpressionNode> expressions;
  std::vector<CompiledLayer> layers;
  CompiledClockConfig clockConfig;
  CompiledCanvasConfig canvasConfig;
};

}  // namespace lamp::live::runtime
