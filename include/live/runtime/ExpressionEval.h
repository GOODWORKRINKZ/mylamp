#pragma once

// Shared expression evaluation primitives for the Lux runtime.
//
// Two evaluators live here:
//  * evaluateOp()      — float. The compiler uses it for constant folding, the executor for
//                        the once-per-frame pass (layer position, scale, flat colours, ...).
//  * evaluateOpFixed() — Q20.12 fixed point in int32_t. The executor uses it for everything
//                        that runs per pixel / per column / per row. The ESP32-C3 has no FPU,
//                        so every float operation is a ~100-cycle library call while a fixed
//                        multiply is two instructions.
//
// Both evaluators implement the same semantics; the fixed one keeps results within
// ±1/4096 of the float one for in-range inputs and saturates instead of wrapping.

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
// What x can be shifted by without a change to the picture; a flat canvas has no such shift.
constexpr float kCanvasPeriod = lamp::config::kCanvasIsRound ? kCanvasWidth : 0.0f;

// Value noise repeats every kNoiseLatticePeriod units along each axis. The period is far
// beyond anything visible and lets the executor reduce unbounded arguments such as t * k
// modulo the period before converting them to fixed point.
constexpr int32_t kNoiseLatticeMask = 0xFFFF;
constexpr float kNoiseLatticePeriod = 65536.0f;

struct PixelContext {
  float timeSeconds = 0.0f;
  float deltaSeconds = 0.0f;
  float temperatureC = 0.0f;
  float humidityPercent = 0.0f;
  float x = 0.0f;   // DSL x: 0..31 around the cylinder
  float y = 0.0f;   // DSL y: 0..15 along the height
  float nx = 0.0f;  // x / 32  (periodic-friendly)
  float ny = 0.0f;  // y / 15
  float loop = 0.0f;  // the variable of `for` on this pass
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
  // The seed keeps the origin from hashing to exactly zero. Lattice coordinates are masked
  // so the noise field is periodic (see kNoiseLatticePeriod).
  uint32_t h = 0x9E3779B9U + static_cast<uint32_t>(x & kNoiseLatticeMask) * 374761393U +
               static_cast<uint32_t>(y & kNoiseLatticeMask) * 668265263U +
               static_cast<uint32_t>(z & kNoiseLatticeMask) * 2246822519U;
  h = (h ^ (h >> 13)) * 1274126177U;
  return h ^ (h >> 16);
}

inline float hashToUnit(uint32_t h) {
  return static_cast<float>(h & 0xFFFFFFU) * (1.0f / 16777216.0f);
}

// Shared HSV sector math: hue in 1/1536 turns, saturation and value in 0..255.
inline lamp::Rgb hsvSectorToRgb(int hue1536, int s8, int v8) {
  const int sector = hue1536 >> 8;
  const int f = hue1536 & 255;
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

// Distance on the canvas. On a round one x goes the shorter way around, y is linear.
inline float canvasDistance(float x1, float y1, float x2, float y2) {
  float dx = std::fabs(x1 - x2);
  if (lamp::config::kCanvasIsRound) {
    dx = dx - kCanvasWidth * std::floor(dx / kCanvasWidth);
    if (dx > kCanvasWidth * 0.5f) dx = kCanvasWidth - dx;
  }
  const float dy = y1 - y2;
  return std::sqrt(dx * dx + dy * dy);
}

inline float unitRandom(uint32_t raw) {
  return static_cast<float>(raw >> 8) * (1.0f / 16777216.0f);
}

inline uint8_t toChannel(float value) {
  return static_cast<uint8_t>(clampFloat(value, 0.0f, 255.0f) + 0.5f);
}

// HSV → RGB with integer sector math: only four float operations per call.
inline lamp::Rgb hsvToRgb(float hueDegrees, float saturation, float value) {
  float turns = hueDegrees * (1.0f / 360.0f);
  turns -= std::floor(turns);
  int hue = static_cast<int>(turns * 1536.0f);  // 6 sectors × 256 steps
  if (hue < 0) hue = 0;
  if (hue > 1535) hue = 1535;
  const int s8 = static_cast<int>(clampFloat(saturation, 0.0f, 1.0f) * 255.0f + 0.5f);
  const int v8 = static_cast<int>(clampFloat(value, 0.0f, 1.0f) * 255.0f + 0.5f);
  return detail::hsvSectorToRgb(hue, s8, v8);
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
    case ExpressionOp::kLoop:
      return context.loop;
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
      return canvasDistance(child(0), child(1), child(2), child(3));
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

// ─────────────────────────────────────────────────────────────────────────────
//  Fixed point (Q20.12)
// ─────────────────────────────────────────────────────────────────────────────
//
// A Fixed holds value × 4096 in an int32_t: ±524288 with a resolution of 1/4096.
// Intermediate products use int64_t and every result saturates instead of wrapping.

using Fixed = int32_t;

constexpr int kFixedShift = 12;
constexpr Fixed kFixedOne = 1 << kFixedShift;        // 4096
constexpr Fixed kFixedHalf = kFixedOne / 2;
constexpr Fixed kFixedFractionMask = kFixedOne - 1;
constexpr Fixed kFixedMax = INT32_MAX;
constexpr Fixed kFixedMin = INT32_MIN;
constexpr float kFixedLimit = 524288.0f;             // |value| beyond this saturates

struct FixedPixelContext {
  Fixed timeSeconds = 0;
  Fixed deltaSeconds = 0;
  Fixed temperatureC = 0;
  Fixed humidityPercent = 0;
  Fixed x = 0;
  Fixed y = 0;
  Fixed nx = 0;
  Fixed ny = 0;
  Fixed loop = 0;
};

inline Fixed saturateFixed(int64_t value) {
  if (value > static_cast<int64_t>(kFixedMax)) return kFixedMax;
  if (value < static_cast<int64_t>(kFixedMin)) return kFixedMin;
  return static_cast<Fixed>(value);
}

// Float → fixed with rounding to nearest and saturation. NaN maps to 0.
inline Fixed toFixed(float value) {
  const float scaled = value * static_cast<float>(kFixedOne);
  if (!(scaled == scaled)) return 0;
  if (scaled >= 2147483520.0f) return kFixedMax;
  if (scaled <= -2147483648.0f) return kFixedMin;
  return static_cast<Fixed>(scaled + (scaled >= 0.0f ? 0.5f : -0.5f));
}

inline float fromFixed(Fixed value) {
  return static_cast<float>(value) * (1.0f / static_cast<float>(kFixedOne));
}

// Integer → fixed; the integer must be within ±524287.
inline Fixed fixedFromInt(int32_t value) {
  return value * kFixedOne;
}

inline Fixed addFixed(Fixed a, Fixed b) {
  return saturateFixed(static_cast<int64_t>(a) + b);
}

inline Fixed subFixed(Fixed a, Fixed b) {
  return saturateFixed(static_cast<int64_t>(a) - b);
}

inline Fixed negFixed(Fixed a) {
  return a == kFixedMin ? kFixedMax : -a;
}

inline Fixed absFixed(Fixed a) {
  return a < 0 ? negFixed(a) : a;
}

// Rounds to nearest (ties away from zero are not needed at 1/4096 resolution).
inline Fixed mulFixed(Fixed a, Fixed b) {
  return saturateFixed((static_cast<int64_t>(a) * b + kFixedHalf) >> kFixedShift);
}

// Division by zero yields 0, matching the float evaluator. The quotient truncates toward
// zero like C++ integer division.
inline Fixed divFixed(Fixed a, Fixed b) {
  if (b == 0) return 0;
  if (a > -(1 << 19) && a < (1 << 19)) {
    // |a| × 4096 fits in 32 bits: use the hardware divider.
    return (a * kFixedOne) / b;
  }
  return saturateFixed((static_cast<int64_t>(a) * kFixedOne) / b);
}

inline Fixed floorFixed(Fixed a) {
  return a & ~kFixedFractionMask;
}

inline Fixed fractFixed(Fixed a) {
  return a & kFixedFractionMask;
}

inline Fixed clampFixed(Fixed value, Fixed minValue, Fixed maxValue) {
  return value < minValue ? minValue : (value > maxValue ? maxValue : value);
}

inline uint32_t isqrt32(uint32_t n) {
  if (n == 0) return 0;
  uint32_t result = 0;
  // Highest power of four not above n.
  uint32_t bit = 1U << ((31 - __builtin_clz(n)) & ~1);
  while (bit != 0) {
    if (n >= result + bit) {
      n -= result + bit;
      result = (result >> 1) + bit;
    } else {
      result >>= 1;
    }
    bit >>= 2;
  }
  return result;
}

inline uint32_t isqrt64(uint64_t n) {
  if (n <= 0xFFFFFFFFULL) return isqrt32(static_cast<uint32_t>(n));
  // Scale down by an even power of two so the argument fits 32 bits, then scale the root
  // back up. Only values above 2^20 in Q24 (i.e. squares of > 1024) take this path.
  int shift = 2;
  while ((n >> shift) > 0xFFFFFFFFULL) shift += 2;
  return isqrt32(static_cast<uint32_t>(n >> shift)) << (shift / 2);
}

inline Fixed sqrtFixed(Fixed value) {
  if (value <= 0) return 0;
  return static_cast<Fixed>(isqrt64(static_cast<uint64_t>(value) << kFixedShift));
}

namespace detail {

// Sine table in Q14 (one sign bit spare in int16_t), 256 entries per turn plus guards.
struct FixedSinTable {
  int16_t values[258];
  FixedSinTable() {
    for (int i = 0; i < 258; ++i) {
      values[i] = static_cast<int16_t>(
          std::lround(std::sin(static_cast<double>(i) * (6.283185307179586 / 256.0)) * 16384.0));
    }
  }
};

inline const FixedSinTable& fixedSinTable() {
  static const FixedSinTable table;
  return table;
}

// 16 / (2π) in Q28: converts Q12 radians into Q16 turns with one 32×32→64 multiply.
constexpr int32_t kFixedTurnsScale = 683565276;

// Sine of a phase given in 1/65536 turns.
inline Fixed sinFromPhase16(uint32_t phase16) {
  const uint32_t index = (phase16 >> 8) & 0xFFU;
  const int32_t fraction = static_cast<int32_t>(phase16 & 0xFFU);
  const int16_t* table = fixedSinTable().values;
  const int32_t a = table[index];
  const int32_t b = table[index + 1];
  const int32_t q14 = a + (((b - a) * fraction) >> 8);
  return (q14 + 2) >> 2;
}

inline uint32_t radiansToPhase16(Fixed radians) {
  return static_cast<uint32_t>((static_cast<int64_t>(radians) * kFixedTurnsScale) >> 28);
}

// Hermite curve t² (3 − 2t) for t in [0, 1] (Q12).
inline Fixed hermiteFixed(Fixed t) {
  const int32_t t2 = (t * t) >> kFixedShift;
  return (t2 * (3 * kFixedOne - 2 * t)) >> kFixedShift;
}

}  // namespace detail

inline Fixed sinFixed(Fixed radians) {
  return detail::sinFromPhase16(detail::radiansToPhase16(radians) & 0xFFFFU);
}

inline Fixed cosFixed(Fixed radians) {
  return detail::sinFromPhase16((detail::radiansToPhase16(radians) + 16384U) & 0xFFFFU);
}

inline Fixed smoothstepFixed(Fixed edge0, Fixed edge1, Fixed value) {
  const Fixed span = subFixed(edge1, edge0);
  if (span == 0) return value < edge0 ? 0 : kFixedOne;
  const Fixed normalized = clampFixed(divFixed(subFixed(value, edge0), span), 0, kFixedOne);
  return detail::hermiteFixed(normalized);
}

inline Fixed triFixed(Fixed value) {
  return kFixedOne - absFixed(2 * fractFixed(value) - kFixedOne);
}

inline Fixed easeFixed(Fixed value) {
  return detail::hermiteFixed(clampFixed(value, 0, kFixedOne));
}

// Same lattice and hash as valueNoise(); corner values are the top 12 of the 24 bits the
// float version uses, so both agree within 1/4096 plus interpolation rounding.
inline Fixed valueNoiseFixed(Fixed x, Fixed y, Fixed z) {
  const int32_t ix = x >> kFixedShift;
  const int32_t iy = y >> kFixedShift;
  const int32_t iz = z >> kFixedShift;
  const Fixed tx = detail::hermiteFixed(fractFixed(x));
  const Fixed ty = detail::hermiteFixed(fractFixed(y));
  const Fixed rawTz = fractFixed(z);

  const auto corner = [&](int32_t dx, int32_t dy, int32_t dz) -> int32_t {
    return static_cast<int32_t>((detail::hash3(ix + dx, iy + dy, iz + dz) >> 12) & 0xFFFU);
  };
  const auto lerp = [](int32_t a, int32_t b, Fixed t) -> int32_t {
    return a + (((b - a) * t) >> kFixedShift);
  };

  const int32_t x00 = lerp(corner(0, 0, 0), corner(1, 0, 0), tx);
  const int32_t x10 = lerp(corner(0, 1, 0), corner(1, 1, 0), tx);
  const int32_t front = lerp(x00, x10, ty);
  if (rawTz == 0) {
    return front;
  }
  const Fixed tz = detail::hermiteFixed(rawTz);
  const int32_t x01 = lerp(corner(0, 0, 1), corner(1, 0, 1), tx);
  const int32_t x11 = lerp(corner(0, 1, 1), corner(1, 1, 1), tx);
  const int32_t back = lerp(x01, x11, ty);
  return lerp(front, back, tz);
}

inline Fixed canvasDistanceFixed(Fixed x1, Fixed y1, Fixed x2, Fixed y2) {
  constexpr int64_t kWidth = static_cast<int64_t>(kCanvasWidthInt) * kFixedOne;
  int64_t dx = static_cast<int64_t>(x1) - x2;
  if (dx < 0) dx = -dx;
  if (lamp::config::kCanvasIsRound) {
    dx &= kWidth - 1;  // kWidth is a power of two
    if (dx > kWidth / 2) dx = kWidth - dx;
  }
  dx = saturateFixed(dx);
  const int64_t dy = saturateFixed(static_cast<int64_t>(y1) - y2);
  // Q24 sum: dx² ≤ 2^62, dy² ≤ 2^62 → fits in uint64_t.
  const uint64_t sum = static_cast<uint64_t>(dx * dx) + static_cast<uint64_t>(dy * dy);
  return saturateFixed(static_cast<int64_t>(isqrt64(sum)));
}

inline Fixed powFixed(Fixed base, Fixed exponent) {
  if (base <= 0) return 0;
  if ((exponent & kFixedFractionMask) == 0) {
    const int32_t integerExponent = exponent >> kFixedShift;
    if (integerExponent >= 0 && integerExponent <= 8) {
      Fixed result = kFixedOne;
      for (int32_t i = 0; i < integerExponent; ++i) result = mulFixed(result, base);
      return result;
    }
  }
  if (exponent == kFixedHalf) return sqrtFixed(base);
  return toFixed(std::pow(fromFixed(base), fromFixed(exponent)));
}

// random(max): 24 bits of entropy scaled to [0, max).
inline Fixed randomFixed(uint32_t raw, Fixed maxValue) {
  if (maxValue <= 0) return 0;
  return static_cast<Fixed>((static_cast<uint64_t>(raw >> 8) * static_cast<uint32_t>(maxValue)) >> 24);
}

inline uint8_t toChannelFixed(Fixed value) {
  if (value <= 0) return 0;
  if (value >= 255 * kFixedOne) return 255;
  return static_cast<uint8_t>((value + kFixedHalf) >> kFixedShift);
}

// Alpha in 0..1 (Q12) → 0..256 integer blend factor.
inline int fixedToAlpha256(Fixed value) {
  if (value <= 0) return 0;
  if (value >= kFixedOne) return 256;
  return (value + 8) >> 4;
}

inline lamp::Rgb hsvToRgbFixed(Fixed hueDegrees, Fixed saturation, Fixed value) {
  // hue1536 = floor(h × 1536 / 360) mod 1536; 1536 / 360 = 64 / 15.
  int64_t hue = (static_cast<int64_t>(hueDegrees) * 64) / 15;
  hue >>= kFixedShift;
  hue %= 1536;
  if (hue < 0) hue += 1536;
  const int s8 = (clampFixed(saturation, 0, kFixedOne) * 255 + kFixedHalf) >> kFixedShift;
  const int v8 = (clampFixed(value, 0, kFixedOne) * 255 + kFixedHalf) >> kFixedShift;
  return detail::hsvSectorToRgb(static_cast<int>(hue), s8, v8);
}

inline lamp::Rgb resolveColorFixed(const CompiledColor& color, const Fixed* values) {
  const auto channel = [&](int slot) -> Fixed {
    const int16_t index = color.channels[slot];
    return index < 0 ? 0 : values[index];
  };
  if (color.model == ColorModel::kHsv) {
    return hsvToRgbFixed(channel(0), channel(1), channel(2));
  }
  return lamp::Rgb{toChannelFixed(channel(0)), toChannelFixed(channel(1)), toChannelFixed(channel(2))};
}

// Reduces a frame-level value modulo the period its fixed-point consumers are invariant
// under (ExpressionNode::modulus), so t × k never saturates in sin(), hue, fract(), noise().
inline float reducePeriodic(float value, float modulus) {
  if (modulus <= 0.0f) return value;
  return value - modulus * std::floor(value / modulus);
}

// Fixed-point twin of evaluateOp(): same operations, same semantics, int32 arithmetic.
template <typename RandomFn>
inline Fixed evaluateOpFixed(const ExpressionNode& node, const Fixed* values, const FixedPixelContext& context,
                             RandomFn&& randomSource) {
  const auto child = [&](int slot) -> Fixed {
    const int16_t index = node.children[slot];
    return index < 0 ? 0 : values[index];
  };

  switch (node.op) {
    case ExpressionOp::kConstant:
      return node.fixedConstant;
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
    case ExpressionOp::kLoop:
      return context.loop;
    case ExpressionOp::kAdd:
      return addFixed(child(0), child(1));
    case ExpressionOp::kSubtract:
      return subFixed(child(0), child(1));
    case ExpressionOp::kMultiply:
      return mulFixed(child(0), child(1));
    case ExpressionOp::kDivide:
      return divFixed(child(0), child(1));
    case ExpressionOp::kModulo: {
      const Fixed denominator = child(1);
      if (denominator == 0) return 0;
      const Fixed numerator = child(0);
      if (numerator == kFixedMin && denominator == -1) return 0;
      return numerator % denominator;
    }
    case ExpressionOp::kNegate:
      return negFixed(child(0));
    case ExpressionOp::kSin:
      return sinFixed(child(0));
    case ExpressionOp::kCos:
      return cosFixed(child(0));
    case ExpressionOp::kAbs:
      return absFixed(child(0));
    case ExpressionOp::kMin: {
      const Fixed a = child(0);
      const Fixed b = child(1);
      return a < b ? a : b;
    }
    case ExpressionOp::kMax: {
      const Fixed a = child(0);
      const Fixed b = child(1);
      return a > b ? a : b;
    }
    case ExpressionOp::kClamp:
      return clampFixed(child(0), child(1), child(2));
    case ExpressionOp::kMix: {
      const Fixed a = child(0);
      return addFixed(a, mulFixed(subFixed(child(1), a), child(2)));
    }
    case ExpressionOp::kSmoothstep:
      return smoothstepFixed(child(0), child(1), child(2));
    case ExpressionOp::kFloor:
      return floorFixed(child(0));
    case ExpressionOp::kFract:
      return fractFixed(child(0));
    case ExpressionOp::kSqrt:
      return sqrtFixed(child(0));
    case ExpressionOp::kPow:
      return powFixed(child(0), child(1));
    case ExpressionOp::kStep:
      return child(1) >= child(0) ? kFixedOne : 0;
    case ExpressionOp::kTri:
      return triFixed(child(0));
    case ExpressionOp::kEase:
      return easeFixed(child(0));
    case ExpressionOp::kNoise:
      return valueNoiseFixed(child(0), child(1), child(2));
    case ExpressionOp::kDist:
      return canvasDistanceFixed(child(0), child(1), child(2), child(3));
    case ExpressionOp::kRandom:
    case ExpressionOp::kRandf: {
      const Fixed maxValue = child(0);
      if (maxValue <= 0) return 0;
      return randomFixed(randomSource(), maxValue);
    }
    case ExpressionOp::kGt:
      return child(0) > child(1) ? kFixedOne : 0;
    case ExpressionOp::kLt:
      return child(0) < child(1) ? kFixedOne : 0;
    case ExpressionOp::kGte:
      return child(0) >= child(1) ? kFixedOne : 0;
    case ExpressionOp::kLte:
      return child(0) <= child(1) ? kFixedOne : 0;
    case ExpressionOp::kEq:
      return child(0) == child(1) ? kFixedOne : 0;
    case ExpressionOp::kNeq:
      return child(0) != child(1) ? kFixedOne : 0;
    case ExpressionOp::kAnd:
      return (child(0) != 0 && child(1) != 0) ? kFixedOne : 0;
    case ExpressionOp::kOr:
      return (child(0) != 0 || child(1) != 0) ? kFixedOne : 0;
    case ExpressionOp::kNot:
      return child(0) == 0 ? kFixedOne : 0;
    case ExpressionOp::kIf:
      return child(0) != 0 ? child(1) : child(2);
  }

  return 0;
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
    case ExpressionOp::kLoop:
      return kDepLoop;
    default:
      return kDepNone;
  }
}

// Leaves whose value is not known at compile time.
inline bool isContextLeaf(ExpressionOp op) {
  return op == ExpressionOp::kTime || op == ExpressionOp::kDeltaTime || op == ExpressionOp::kTemperature ||
         op == ExpressionOp::kHumidity || op == ExpressionOp::kLoop || isPixelLeaf(op) || isRandomOp(op);
}

}  // namespace lamp::live::runtime
