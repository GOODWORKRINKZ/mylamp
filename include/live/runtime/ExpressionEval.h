#pragma once

// Shared expression evaluation primitives for the Lux runtime.
//
// The compiler uses evaluateOp() for constant folding, the executor uses it for the
// per-frame and per-pixel passes. Everything here is deliberately float-only and
// branch-light: the ESP32-C3 has no FPU, so every libm call is software.

#include <stdint.h>

#include <cmath>

#include "AppConfig.h"
#include "FrameBuffer.h"
#include "live/runtime/CompiledProgram.h"

namespace lamp::live::runtime {

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

// Canvas size as seen from the DSL: x runs around the cylinder, y along its height.
constexpr int32_t kCanvasWidthInt = lamp::config::kLogicalHeight;   // 32
constexpr int32_t kCanvasHeightInt = lamp::config::kLogicalWidth;   // 16
constexpr float kCanvasWidth = static_cast<float>(kCanvasWidthInt);
constexpr float kCanvasHeight = static_cast<float>(kCanvasHeightInt);

struct PixelContext {
  float timeSeconds = 0.0f;
  float deltaSeconds = 0.0f;
  float temperatureC = 0.0f;
  float humidityPercent = 0.0f;
  float x = 0.0f;   // DSL x: 0..31 around the cylinder
  float y = 0.0f;   // DSL y: 0..15 along the height
  float nx = 0.0f;  // x / 32  (periodic-friendly)
  float ny = 0.0f;  // y / 15
};

namespace detail {

// 256-entry sine table with linear interpolation. Max abs error ≈ 7.5e-5, which is
// invisible on an 8-bit LED and far cheaper than libm sinf for large arguments.
struct SinTable {
  float values[258];
  SinTable() {
    for (int i = 0; i < 258; ++i) {
      values[i] = static_cast<float>(std::sin(static_cast<double>(i) * (6.283185307179586 / 256.0)));
    }
  }
};

inline const SinTable& sinTable() {
  static const SinTable table;
  return table;
}

inline uint32_t hash3(int32_t x, int32_t y, int32_t z) {
  // The seed keeps the origin from hashing to exactly zero.
  uint32_t h = 0x9E3779B9U + static_cast<uint32_t>(x) * 374761393U + static_cast<uint32_t>(y) * 668265263U +
               static_cast<uint32_t>(z) * 2246822519U;
  h = (h ^ (h >> 13)) * 1274126177U;
  return h ^ (h >> 16);
}

inline float hashToUnit(uint32_t h) {
  return static_cast<float>(h & 0xFFFFFFU) * (1.0f / 16777216.0f);
}

}  // namespace detail

inline float fastSin(float radians) {
  float turns = radians * (1.0f / kTwoPi);
  turns -= std::floor(turns);
  const float position = turns * 256.0f;
  int index = static_cast<int>(position);
  if (index < 0) index = 0;
  if (index > 256) index = 256;
  const float fraction = position - static_cast<float>(index);
  const float* table = detail::sinTable().values;
  const float a = table[index];
  return a + (table[index + 1] - a) * fraction;
}

inline float fastCos(float radians) {
  return fastSin(radians + kPi * 0.5f);
}

inline float clampFloat(float value, float minValue, float maxValue) {
  return value < minValue ? minValue : (value > maxValue ? maxValue : value);
}

inline float smoothstepFloat(float edge0, float edge1, float value) {
  const float span = edge1 - edge0;
  if (span == 0.0f) return value < edge0 ? 0.0f : 1.0f;
  const float normalized = clampFloat((value - edge0) / span, 0.0f, 1.0f);
  return normalized * normalized * (3.0f - 2.0f * normalized);
}

inline float fractFloat(float value) {
  return value - std::floor(value);
}

// Smooth value noise in [0, 1], roughly one feature per unit of input.
inline float valueNoise(float x, float y, float z) {
  const float fx = std::floor(x);
  const float fy = std::floor(y);
  const float fz = std::floor(z);
  const int32_t ix = static_cast<int32_t>(fx);
  const int32_t iy = static_cast<int32_t>(fy);
  const int32_t iz = static_cast<int32_t>(fz);
  float tx = x - fx;
  float ty = y - fy;
  float tz = z - fz;
  tx = tx * tx * (3.0f - 2.0f * tx);
  ty = ty * ty * (3.0f - 2.0f * ty);
  tz = tz * tz * (3.0f - 2.0f * tz);

  const auto corner = [&](int32_t dx, int32_t dy, int32_t dz) {
    return detail::hashToUnit(detail::hash3(ix + dx, iy + dy, iz + dz));
  };

  const float c000 = corner(0, 0, 0);
  const float c100 = corner(1, 0, 0);
  const float c010 = corner(0, 1, 0);
  const float c110 = corner(1, 1, 0);
  const float x00 = c000 + (c100 - c000) * tx;
  const float x10 = c010 + (c110 - c010) * tx;
  const float front = x00 + (x10 - x00) * ty;
  if (tz <= 0.0f) {
    return front;
  }

  const float c001 = corner(0, 0, 1);
  const float c101 = corner(1, 0, 1);
  const float c011 = corner(0, 1, 1);
  const float c111 = corner(1, 1, 1);
  const float x01 = c001 + (c101 - c001) * tx;
  const float x11 = c011 + (c111 - c011) * tx;
  const float back = x01 + (x11 - x01) * ty;
  return front + (back - front) * tz;
}

// Distance on the cylinder: x wraps around the circumference, y is linear.
inline float cylinderDistance(float x1, float y1, float x2, float y2) {
  float dx = std::fabs(x1 - x2);
  dx = dx - kCanvasWidth * std::floor(dx / kCanvasWidth);
  if (dx > kCanvasWidth * 0.5f) dx = kCanvasWidth - dx;
  const float dy = y1 - y2;
  return std::sqrt(dx * dx + dy * dy);
}

inline float unitRandom(uint32_t raw) {
  return static_cast<float>(raw >> 8) * (1.0f / 16777216.0f);
}

inline uint8_t toChannel(float value) {
  return static_cast<uint8_t>(clampFloat(value, 0.0f, 255.0f) + 0.5f);
}

// HSV → RGB with integer sector math: only four float operations per call, which matters
// on a core without an FPU (this runs for every shaded pixel of hsv() layers).
inline lamp::Rgb hsvToRgb(float hueDegrees, float saturation, float value) {
  float turns = hueDegrees * (1.0f / 360.0f);
  turns -= std::floor(turns);
  int hue = static_cast<int>(turns * 1536.0f);  // 6 sectors × 256 steps
  if (hue < 0) hue = 0;
  if (hue > 1535) hue = 1535;
  const int s8 = static_cast<int>(clampFloat(saturation, 0.0f, 1.0f) * 255.0f + 0.5f);
  const int v8 = static_cast<int>(clampFloat(value, 0.0f, 1.0f) * 255.0f + 0.5f);

  const int sector = hue >> 8;
  const int f = hue & 255;
  const int p = (v8 * (255 - s8)) / 255;
  const int q = (v8 * (255 - (s8 * f) / 255)) / 255;
  const int t = (v8 * (255 - (s8 * (255 - f)) / 255)) / 255;

  int r = 0;
  int g = 0;
  int b = 0;
  switch (sector) {
    case 0: r = v8; g = t; b = p; break;
    case 1: r = q; g = v8; b = p; break;
    case 2: r = p; g = v8; b = t; break;
    case 3: r = p; g = q; b = v8; break;
    case 4: r = t; g = p; b = v8; break;
    default: r = v8; g = p; b = q; break;
  }
  return lamp::Rgb{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b)};
}

// Resolves a compiled color from already evaluated expression values.
inline lamp::Rgb resolveColor(const CompiledColor& color, const float* values) {
  const auto channel = [&](int slot) -> float {
    const int16_t index = color.channels[slot];
    return index < 0 ? 0.0f : values[index];
  };
  if (color.model == ColorModel::kHsv) {
    return hsvToRgb(channel(0), channel(1), channel(2));
  }
  return lamp::Rgb{toChannel(channel(0)), toChannel(channel(1)), toChannel(channel(2))};
}

// Evaluates a single node given already-evaluated child values.
// `randomSource` supplies raw 32-bit entropy for random()/randf().
template <typename RandomFn>
inline float evaluateOp(const ExpressionNode& node, const float* values, const PixelContext& context,
                        RandomFn&& randomSource) {
  const auto child = [&](int slot) -> float {
    const int16_t index = node.children[slot];
    return index < 0 ? 0.0f : values[index];
  };

  switch (node.op) {
    case ExpressionOp::kConstant:
      return node.constant;
    case ExpressionOp::kTime:
      return context.timeSeconds;
    case ExpressionOp::kDeltaTime:
      return context.deltaSeconds;
    case ExpressionOp::kTemperature:
      return context.temperatureC;
    case ExpressionOp::kHumidity:
      return context.humidityPercent;
    case ExpressionOp::kCoordX:
      return context.x;
    case ExpressionOp::kCoordY:
      return context.y;
    case ExpressionOp::kCoordNx:
      return context.nx;
    case ExpressionOp::kCoordNy:
      return context.ny;
    case ExpressionOp::kAdd:
      return child(0) + child(1);
    case ExpressionOp::kSubtract:
      return child(0) - child(1);
    case ExpressionOp::kMultiply:
      return child(0) * child(1);
    case ExpressionOp::kDivide: {
      const float denominator = child(1);
      return denominator == 0.0f ? 0.0f : child(0) / denominator;
    }
    case ExpressionOp::kModulo: {
      const float denominator = child(1);
      return denominator == 0.0f ? 0.0f : std::fmod(child(0), denominator);
    }
    case ExpressionOp::kNegate:
      return -child(0);
    case ExpressionOp::kSin:
      return fastSin(child(0));
    case ExpressionOp::kCos:
      return fastCos(child(0));
    case ExpressionOp::kAbs:
      return std::fabs(child(0));
    case ExpressionOp::kMin: {
      const float a = child(0);
      const float b = child(1);
      return a < b ? a : b;
    }
    case ExpressionOp::kMax: {
      const float a = child(0);
      const float b = child(1);
      return a > b ? a : b;
    }
    case ExpressionOp::kClamp:
      return clampFloat(child(0), child(1), child(2));
    case ExpressionOp::kMix: {
      const float a = child(0);
      return a + (child(1) - a) * child(2);
    }
    case ExpressionOp::kSmoothstep:
      return smoothstepFloat(child(0), child(1), child(2));
    case ExpressionOp::kFloor:
      return std::floor(child(0));
    case ExpressionOp::kFract:
      return fractFloat(child(0));
    case ExpressionOp::kSqrt: {
      const float v = child(0);
      return v <= 0.0f ? 0.0f : std::sqrt(v);
    }
    case ExpressionOp::kPow: {
      const float base = child(0);
      const float exponent = child(1);
      if (base <= 0.0f) return 0.0f;
      // Small integer exponents (the common pow(v, 3..6) shaping case) by repeated
      // multiplication: powf is one of the most expensive calls on a soft-float core.
      const int integerExponent = static_cast<int>(exponent);
      if (static_cast<float>(integerExponent) == exponent && integerExponent >= 1 && integerExponent <= 8) {
        float result = base;
        for (int i = 1; i < integerExponent; ++i) result *= base;
        return result;
      }
      return std::pow(base, exponent);
    }
    case ExpressionOp::kStep:
      return child(1) >= child(0) ? 1.0f : 0.0f;
    case ExpressionOp::kTri:
      return 1.0f - std::fabs(2.0f * fractFloat(child(0)) - 1.0f);
    case ExpressionOp::kEase:
      return smoothstepFloat(0.0f, 1.0f, child(0));
    case ExpressionOp::kNoise:
      return valueNoise(child(0), child(1), child(2));
    case ExpressionOp::kDist:
      return cylinderDistance(child(0), child(1), child(2), child(3));
    case ExpressionOp::kRandom:
    case ExpressionOp::kRandf: {
      const float maxValue = child(0);
      if (maxValue <= 0.0f) return 0.0f;
      return unitRandom(randomSource()) * maxValue;
    }
    case ExpressionOp::kGt:
      return child(0) > child(1) ? 1.0f : 0.0f;
    case ExpressionOp::kLt:
      return child(0) < child(1) ? 1.0f : 0.0f;
    case ExpressionOp::kGte:
      return child(0) >= child(1) ? 1.0f : 0.0f;
    case ExpressionOp::kLte:
      return child(0) <= child(1) ? 1.0f : 0.0f;
    case ExpressionOp::kEq:
      return std::fabs(child(0) - child(1)) < 0.00001f ? 1.0f : 0.0f;
    case ExpressionOp::kNeq:
      return std::fabs(child(0) - child(1)) >= 0.00001f ? 1.0f : 0.0f;
    case ExpressionOp::kAnd:
      return (child(0) != 0.0f && child(1) != 0.0f) ? 1.0f : 0.0f;
    case ExpressionOp::kOr:
      return (child(0) != 0.0f || child(1) != 0.0f) ? 1.0f : 0.0f;
    case ExpressionOp::kNot:
      return child(0) == 0.0f ? 1.0f : 0.0f;
    case ExpressionOp::kIf:
      return child(0) != 0.0f ? child(1) : child(2);
  }

  return 0.0f;
}

inline bool isRandomOp(ExpressionOp op) {
  return op == ExpressionOp::kRandom || op == ExpressionOp::kRandf;
}

// Leaves whose value changes from pixel to pixel.
inline bool isPixelLeaf(ExpressionOp op) {
  return op == ExpressionOp::kCoordX || op == ExpressionOp::kCoordY || op == ExpressionOp::kCoordNx ||
         op == ExpressionOp::kCoordNy || op == ExpressionOp::kRandom;
}

// Dependency bits contributed by a leaf itself (children are merged by the compiler).
inline uint8_t leafDependencies(ExpressionOp op) {
  switch (op) {
    case ExpressionOp::kCoordX:
    case ExpressionOp::kCoordNx:
      return kDepX;
    case ExpressionOp::kCoordY:
    case ExpressionOp::kCoordNy:
      return kDepY;
    case ExpressionOp::kRandom:
      return kDepRandom;
    default:
      return kDepNone;
  }
}

// Leaves whose value is not known at compile time.
inline bool isContextLeaf(ExpressionOp op) {
  return op == ExpressionOp::kTime || op == ExpressionOp::kDeltaTime || op == ExpressionOp::kTemperature ||
         op == ExpressionOp::kHumidity || isPixelLeaf(op) || isRandomOp(op);
}

}  // namespace lamp::live::runtime
