#pragma once

#include <stdint.h>

#include <string>
#include <vector>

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

static constexpr int16_t kMaxUnrolledLayers = 64;

// What a node's value depends on besides frame-level state (t, sensors, ...).
enum : uint8_t {
  kDepNone = 0,
  kDepX = 1,       // x / nx
  kDepY = 2,       // y / ny
  kDepRandom = 4,  // random() — different for every evaluation
};

struct ExpressionNode {
  ExpressionOp op = ExpressionOp::kConstant;
  // True when the value depends on the pixel being shaded (x, y, nx, ny, random()).
  // Nodes without this flag are evaluated once per frame.
  bool perPixel = false;
  // Bit set of kDep* flags. Nodes that depend on only one axis are evaluated once per
  // column/row instead of once per pixel.
  uint8_t deps = kDepNone;
  float constant = 0.0f;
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

struct CompiledSpritePixel {
  int16_t x = 0;
  int16_t y = 0;
  uint8_t pr = 0;
  uint8_t pg = 0;
  uint8_t pb = 0;
  bool hasPixelColor = false;
};

struct CompiledSprite {
  std::string name;
  int16_t width = 0;
  int16_t height = 0;
  std::vector<CompiledSpritePixel> pixels;
  std::vector<std::vector<CompiledSpritePixel>> frames;
  bool hasPalette = false;
};

struct CompiledLayer {
  std::string name;
  uint16_t spriteIndex = 0;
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
  bool smooth = false;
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
