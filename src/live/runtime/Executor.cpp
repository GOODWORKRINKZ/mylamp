#include "live/runtime/Executor.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "AppConfig.h"
#include "effects/ClockOverlay.h"
#include "live/runtime/ExpressionEval.h"

#ifdef ESP_PLATFORM
#include "esp_system.h"
#else
#include <cstdlib>
#endif

namespace lamp::live::runtime {

namespace {

// Platform-adaptive hardware random
#ifdef ESP_PLATFORM
inline uint32_t hwRandom() { return esp_random(); }
#else
inline uint32_t hwRandom() {
  // rand() may only give 15 bits; combine two draws.
  return (static_cast<uint32_t>(rand()) << 17) ^ static_cast<uint32_t>(rand());
}
#endif

// Layers with at least this many shaded pixels precompute their x-only / y-only nodes
// per column / row (32 + 16 evaluations) instead of per pixel.
constexpr size_t kAxisCacheThreshold = 24;

struct RenderItem {
  float z;
  uint16_t layerIndex;
  bool isClock;
};

lamp::Rgb blendColors(BlendMode blendMode, lamp::Rgb destination, lamp::Rgb source) {
  switch (blendMode) {
    case BlendMode::kNormal:
      return source;
    case BlendMode::kAdd:
      return lamp::Rgb{
          static_cast<uint8_t>(std::min<uint16_t>(255U, destination.r + source.r)),
          static_cast<uint8_t>(std::min<uint16_t>(255U, destination.g + source.g)),
          static_cast<uint8_t>(std::min<uint16_t>(255U, destination.b + source.b)),
      };
    case BlendMode::kMultiply:
      return lamp::Rgb{
          static_cast<uint8_t>((static_cast<uint16_t>(destination.r) * source.r) / 255U),
          static_cast<uint8_t>((static_cast<uint16_t>(destination.g) * source.g) / 255U),
          static_cast<uint8_t>((static_cast<uint16_t>(destination.b) * source.b) / 255U),
      };
    case BlendMode::kScreen:
      return lamp::Rgb{
          static_cast<uint8_t>(255U - ((255U - destination.r) * (255U - source.r)) / 255U),
          static_cast<uint8_t>(255U - ((255U - destination.g) * (255U - source.g)) / 255U),
          static_cast<uint8_t>(255U - ((255U - destination.b) * (255U - source.b)) / 255U),
      };
  }

  return source;
}

// Integer alpha blend: alpha in 0..256.
inline uint8_t lerpChannel(uint8_t from, uint8_t to, int alpha256) {
  return static_cast<uint8_t>(from + ((static_cast<int>(to) - static_cast<int>(from)) * alpha256) / 256);
}

inline int floatToAlpha256(float alpha) {
  return static_cast<int>(clampFloat(alpha, 0.0f, 1.0f) * 256.0f + 0.5f);
}

inline int32_t wrapX(int32_t x) {
  x %= kCanvasWidthInt;
  return x < 0 ? x + kCanvasWidthInt : x;
}

// Paints one canvas cell given DSL coordinates (x around the cylinder, y along its height).
// `alpha256` is the layer opacity in 0..256.
inline void paintCell(lamp::FrameBuffer& frameBuffer, int32_t dslX, int32_t dslY, lamp::Rgb source,
                      int alpha256, BlendMode blendMode) {
  if (dslY < 0 || dslY >= kCanvasHeightInt || alpha256 <= 0) {
    return;
  }
  const int16_t physX = static_cast<int16_t>(dslY);
  const int16_t physY = static_cast<int16_t>(wrapX(dslX));
  const lamp::Rgb destination = frameBuffer.getPixel(physX, physY);
  lamp::Rgb result = blendColors(blendMode, destination, source);
  if (alpha256 < 256) {
    result = lamp::Rgb{lerpChannel(destination.r, result.r, alpha256), lerpChannel(destination.g, result.g, alpha256),
                       lerpChannel(destination.b, result.b, alpha256)};
  }
  frameBuffer.setPixel(physX, physY, result);
}

inline void setPixelContext(FixedPixelContext& context, int32_t wrappedX, int32_t dslY) {
  context.x = fixedFromInt(wrappedX);
  context.y = fixedFromInt(dslY);
  context.nx = context.x / kCanvasWidthInt;  // exact: 32 is a power of two
  context.ny = (context.y + (kCanvasHeightInt - 1) / 2) / (kCanvasHeightInt - 1);
}

inline float valueAt(const std::vector<float>& values, int16_t index, float fallback) {
  return index < 0 ? fallback : values[static_cast<size_t>(index)];
}

// Per-layer shading state: evaluates, in fixed point, the nodes that depend on the shaded pixel.
class LayerShader {
 public:
  LayerShader(const CompiledProgram& program, const CompiledLayer& layer, Fixed* values,
              FixedPixelContext& context, std::vector<Fixed>& xCache, std::vector<Fixed>& yCache,
              size_t shadedPixels)
      : program_(program), layer_(layer), values_(values), context_(context), xCache_(xCache), yCache_(yCache) {
    useCache_ = shadedPixels >= kAxisCacheThreshold && (!layer.xNodes.empty() || !layer.yNodes.empty());
    if (!useCache_) return;

    xCache_.resize(layer.xNodes.size() * static_cast<size_t>(kCanvasWidthInt));
    yCache_.resize(layer.yNodes.size() * static_cast<size_t>(kCanvasHeightInt));
    for (int32_t x = 0; x < kCanvasWidthInt; ++x) {
      setPixelContext(context_, x, 0);
      for (size_t i = 0; i < layer.xNodes.size(); ++i) {
        const int16_t node = layer.xNodes[i];
        values_[node] =
            evaluateOpFixed(program.expressions[static_cast<size_t>(node)], values_, context_, hwRandom);
        xCache_[i * static_cast<size_t>(kCanvasWidthInt) + static_cast<size_t>(x)] = values_[node];
      }
    }
    for (int32_t y = 0; y < kCanvasHeightInt; ++y) {
      setPixelContext(context_, 0, y);
      for (size_t i = 0; i < layer.yNodes.size(); ++i) {
        const int16_t node = layer.yNodes[i];
        values_[node] =
            evaluateOpFixed(program.expressions[static_cast<size_t>(node)], values_, context_, hwRandom);
        yCache_[i * static_cast<size_t>(kCanvasHeightInt) + static_cast<size_t>(y)] = values_[node];
      }
    }
  }

  // Evaluates the layer's per-pixel nodes for canvas cell (x, y); y must be inside the canvas.
  void shade(int32_t dslX, int32_t dslY) {
    const int32_t wrapped = wrapX(dslX);
    setPixelContext(context_, wrapped, dslY);
    if (useCache_) {
      for (size_t i = 0; i < layer_.xNodes.size(); ++i) {
        values_[layer_.xNodes[i]] = xCache_[i * static_cast<size_t>(kCanvasWidthInt) + static_cast<size_t>(wrapped)];
      }
      for (size_t i = 0; i < layer_.yNodes.size(); ++i) {
        values_[layer_.yNodes[i]] = yCache_[i * static_cast<size_t>(kCanvasHeightInt) + static_cast<size_t>(dslY)];
      }
    } else {
      evaluateList(layer_.xNodes);
      evaluateList(layer_.yNodes);
    }
    evaluateList(layer_.pixelNodes);
  }

 private:
  void evaluateList(const std::vector<int16_t>& nodes) {
    for (const int16_t index : nodes) {
      values_[index] = evaluateOpFixed(program_.expressions[static_cast<size_t>(index)], values_, context_, hwRandom);
    }
  }

  const CompiledProgram& program_;
  const CompiledLayer& layer_;
  Fixed* values_;
  FixedPixelContext& context_;
  std::vector<Fixed>& xCache_;
  std::vector<Fixed>& yCache_;
  bool useCache_ = false;
};

}  // namespace

void Executor::render(const CompiledProgram& program, const ExecutionContext& context,
                      lamp::FrameBuffer& frameBuffer) const {
  const std::vector<ExpressionNode>& nodes = program.expressions;
  values_.resize(nodes.size());
  fixedValues_.resize(nodes.size());
  float* values = values_.data();
  Fixed* fixed = fixedValues_.data();

  PixelContext pixelContext;
  pixelContext.timeSeconds = context.timeSeconds;
  pixelContext.deltaSeconds = context.deltaSeconds;
  pixelContext.temperatureC = context.temperatureC;
  pixelContext.humidityPercent = context.humidityPercent;

  // Frame pass (float): evaluate every node once. Per-pixel nodes get a provisional value
  // at (0, 0), which is what layer-level properties (x, y, scale, ...) use.
  for (size_t index = 0; index < nodes.size(); ++index) {
    values[index] = evaluateOp(nodes[index], values, pixelContext, hwRandom);
  }

  // Boundary pass: frame-level values that per-pixel shading reads are converted to fixed
  // point once per frame, reduced modulo the period their consumers are invariant under.
  for (size_t index = 0; index < nodes.size(); ++index) {
    const ExpressionNode& node = nodes[index];
    if (!node.boundary) continue;
    fixed[index] = node.op == ExpressionOp::kConstant ? node.fixedConstant
                                                       : toFixed(reducePeriodic(values[index], node.modulus));
  }

  FixedPixelContext fixedContext;
  fixedContext.timeSeconds = toFixed(context.timeSeconds);
  fixedContext.deltaSeconds = toFixed(context.deltaSeconds);
  fixedContext.temperatureC = toFixed(context.temperatureC);
  fixedContext.humidityPercent = toFixed(context.humidityPercent);

  // Canvas: either start from black or keep a faded copy of the previous frame (trails).
  if (program.canvasConfig.fadeExpression >= 0) {
    const float fade = clampFloat(values[program.canvasConfig.fadeExpression], 0.0f, 1.0f);
    frameBuffer.fade(static_cast<uint8_t>(fade * 255.0f + 0.5f));
  } else {
    frameBuffer.clear();
  }

  // Collect visible layers (+ clock) and sort by z. Stable insertion sort keeps declaration
  // order for equal z values.
  RenderItem items[kMaxUnrolledLayers + 1];
  size_t itemCount = 0;

  for (size_t i = 0; i < program.layers.size() && itemCount < static_cast<size_t>(kMaxUnrolledLayers); ++i) {
    const CompiledLayer& layer = program.layers[i];
    if (layer.spriteIndex >= program.sprites.size()) continue;
    if (valueAt(values_, layer.visibleExpression, 1.0f) <= 0.0f) continue;
    items[itemCount].z = valueAt(values_, layer.zExpression, 0.0f);
    items[itemCount].layerIndex = static_cast<uint16_t>(i);
    items[itemCount].isClock = false;
    ++itemCount;
  }

  if (program.clockConfig.enabled && context.clockVisible && context.clockOverlay != nullptr &&
      !context.currentTime.empty()) {
    items[itemCount].z = valueAt(values_, program.clockConfig.zExpression, 1.0f);
    items[itemCount].layerIndex = 0;
    items[itemCount].isClock = true;
    ++itemCount;
  }

  for (size_t i = 1; i < itemCount; ++i) {
    const RenderItem current = items[i];
    size_t j = i;
    while (j > 0 && items[j - 1].z > current.z) {
      items[j] = items[j - 1];
      --j;
    }
    items[j] = current;
  }

  for (size_t itemIndex = 0; itemIndex < itemCount; ++itemIndex) {
    const RenderItem& item = items[itemIndex];
    if (item.isClock) {
      const float alpha = clampFloat(valueAt(values_, program.clockConfig.alphaExpression, 1.0f), 0.0f, 1.0f);
      context.clockOverlay->render(context.currentTime, frameBuffer, true, context.nowMs,
                                   context.temperatureC, context.humidityPercent, context.sensorAvailable,
                                   program.clockConfig.blendMode, alpha);
      continue;
    }

    const CompiledLayer& layer = program.layers[item.layerIndex];
    const CompiledSprite& sprite = program.sprites[layer.spriteIndex];

    const float layerX = valueAt(values_, layer.xExpression, 0.0f);
    const float layerY = valueAt(values_, layer.yExpression, 0.0f);
    const int32_t scale = std::max<int32_t>(1, static_cast<int32_t>(std::lround(valueAt(values_, layer.scaleExpression, 1.0f))));
    float rotation = valueAt(values_, layer.rotationExpression, 0.0f);
    // Keep libm trig on the fast path by reducing the angle first.
    rotation -= kTwoPi * std::floor(rotation / kTwoPi);
    const float cosRotation = std::cos(rotation);
    const float sinRotation = std::sin(rotation);

    const bool alphaPerPixel =
        layer.alphaExpression >= 0 && nodes[static_cast<size_t>(layer.alphaExpression)].perPixel;
    const int layerAlpha256 = alphaPerPixel ? 256 : floatToAlpha256(valueAt(values_, layer.alphaExpression, 1.0f));
    if (layerAlpha256 <= 0) continue;
    const bool colorPerPixel = layer.hasPerPixelShading();
    const lamp::Rgb flatColor = colorPerPixel ? lamp::Rgb{0, 0, 0} : resolveColor(layer.color, values);

    const std::vector<CompiledSpritePixel>* framePixels = &sprite.pixels;
    if (!sprite.frames.empty()) {
      int frameIndex = 0;
      if (layer.frameExpression >= 0) {
        const float rawIndex = values[layer.frameExpression];
        const int numFrames = static_cast<int>(sprite.frames.size());
        frameIndex = static_cast<int>(std::floor(rawIndex)) % numFrames;
        if (frameIndex < 0) frameIndex += numFrames;
      }
      framePixels = &sprite.frames[static_cast<size_t>(frameIndex)];
    }

    const size_t shadedPixels = framePixels->size() * static_cast<size_t>(scale) * static_cast<size_t>(scale);
    LayerShader shader(program, layer, fixed, fixedContext, xCache_, yCache_, colorPerPixel ? shadedPixels : 0);
    const auto shadedAlpha256 = [&]() {
      return fixedToAlpha256(fixed[static_cast<size_t>(layer.alphaExpression)]);
    };

    const bool smooth = layer.smooth;
    const float originX = smooth ? layerX : static_cast<float>(std::lround(layerX));
    const float originY = smooth ? layerY : static_cast<float>(std::lround(layerY));
    const float centerX = originX + static_cast<float>(sprite.width * scale) * 0.5f;
    const float centerY = originY + static_cast<float>(sprite.height * scale) * 0.5f;
    const bool rotated = rotation != 0.0f;

    if (smooth) {
      if (smoothCells_.size() != static_cast<size_t>(kCanvasWidthInt * kCanvasHeightInt)) {
        smoothCells_.assign(static_cast<size_t>(kCanvasWidthInt * kCanvasHeightInt), SmoothCell{});
      }
      smoothDirty_.clear();
    }

    for (const CompiledSpritePixel& pixel : *framePixels) {
      for (int32_t scaledY = 0; scaledY < scale; ++scaledY) {
        for (int32_t scaledX = 0; scaledX < scale; ++scaledX) {
          const float pixelCenterX = originX + static_cast<float>(pixel.x * scale + scaledX) + 0.5f;
          const float pixelCenterY = originY + static_cast<float>(pixel.y * scale + scaledY) + 0.5f;
          float targetX = pixelCenterX - 0.5f;
          float targetY = pixelCenterY - 0.5f;
          if (rotated) {
            const float offsetX = pixelCenterX - centerX;
            const float offsetY = pixelCenterY - centerY;
            targetX = centerX + offsetX * cosRotation - offsetY * sinRotation - 0.5f;
            targetY = centerY + offsetX * sinRotation + offsetY * cosRotation - 0.5f;
          }

          if (!smooth) {
            const int32_t renderX = static_cast<int32_t>(std::lround(targetX));
            const int32_t renderY = static_cast<int32_t>(std::lround(targetY));
            if (renderY < 0 || renderY >= kCanvasHeightInt) continue;

            lamp::Rgb source;
            int alpha256 = layerAlpha256;
            if (pixel.hasPixelColor) {
              source = lamp::Rgb{pixel.pr, pixel.pg, pixel.pb};
              if (alphaPerPixel) {
                shader.shade(renderX, renderY);
                alpha256 = shadedAlpha256();
              }
            } else if (colorPerPixel) {
              shader.shade(renderX, renderY);
              source = resolveColorFixed(layer.color, fixed);
              if (alphaPerPixel) alpha256 = shadedAlpha256();
            } else {
              source = flatColor;
            }
            paintCell(frameBuffer, renderX, renderY, source, alpha256, layer.blendMode);
            continue;
          }

          // Sub-pixel splat: distribute the sprite pixel over its four nearest cells.
          const float floorX = std::floor(targetX);
          const float floorY = std::floor(targetY);
          const float fracX = targetX - floorX;
          const float fracY = targetY - floorY;
          const int32_t baseX = static_cast<int32_t>(floorX);
          const int32_t baseY = static_cast<int32_t>(floorY);
          const float weights[4] = {(1.0f - fracX) * (1.0f - fracY), fracX * (1.0f - fracY),
                                    (1.0f - fracX) * fracY, fracX * fracY};
          for (int corner = 0; corner < 4; ++corner) {
            const float weight = weights[corner];
            if (weight < 0.002f) continue;
            const int32_t cellY = baseY + (corner >> 1);
            if (cellY < 0 || cellY >= kCanvasHeightInt) continue;
            const int32_t cellX = wrapX(baseX + (corner & 1));
            const size_t cellIndex = static_cast<size_t>(cellY * kCanvasWidthInt + cellX);
            SmoothCell& cell = smoothCells_[cellIndex];
            if (cell.weight == 0.0f) smoothDirty_.push_back(static_cast<uint16_t>(cellIndex));
            cell.weight += weight;
            if (pixel.hasPixelColor) {
              cell.r += static_cast<float>(pixel.pr) * weight;
              cell.g += static_cast<float>(pixel.pg) * weight;
              cell.b += static_cast<float>(pixel.pb) * weight;
              cell.paletteWeight += weight;
            }
          }
        }
      }
    }

    if (!smooth) continue;

    // Composite the accumulated coverage once per touched cell.
    for (const uint16_t cellIndex : smoothDirty_) {
      SmoothCell& cell = smoothCells_[cellIndex];
      const int32_t cellX = cellIndex % kCanvasWidthInt;
      const int32_t cellY = cellIndex / kCanvasWidthInt;
      const float totalWeight = cell.weight;
      const float layerWeight = totalWeight - cell.paletteWeight;

      lamp::Rgb layerColor = flatColor;
      int alpha256 = layerAlpha256;
      if (colorPerPixel) {
        shader.shade(cellX, cellY);
        layerColor = resolveColorFixed(layer.color, fixed);
        if (alphaPerPixel) alpha256 = shadedAlpha256();
      }

      const float inv = 1.0f / totalWeight;
      const lamp::Rgb source{
          toChannel((cell.r + static_cast<float>(layerColor.r) * layerWeight) * inv),
          toChannel((cell.g + static_cast<float>(layerColor.g) * layerWeight) * inv),
          toChannel((cell.b + static_cast<float>(layerColor.b) * layerWeight) * inv),
      };
      const int coverage256 = floatToAlpha256(totalWeight);
      paintCell(frameBuffer, cellX, cellY, source, (coverage256 * alpha256 + 128) / 256, layer.blendMode);
      cell = SmoothCell{};
    }
  }
}

}  // namespace lamp::live::runtime
