#include "live/runtime/Executor.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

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
// once per column and once per row instead of per pixel.
constexpr size_t kAxisCacheThreshold = 24;

// Further than any sprite reaches, and still an exact whole number for a float.
constexpr float kFarAway = 1048576.0f;

// One drawing of a layer: `pass` tells the passes of a `for` apart.
struct RenderItem {
  float z;
  uint16_t layerIndex;
  int16_t pass;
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

// The column of the canvas a position belongs to; -1 is off a flat canvas. A round one has a
// column for any position.
inline int32_t columnOf(int32_t x) {
  if (!lamp::config::kCanvasIsRound) return x >= 0 && x < kCanvasWidthInt ? x : -1;
  x %= kCanvasWidthInt;
  return x < 0 ? x + kCanvasWidthInt : x;
}

// Paints one canvas cell given DSL coordinates: x is a column that exists, y may be outside.
// `alpha256` is the layer opacity in 0..256.
inline void paintCell(lamp::FrameBuffer& frameBuffer, int32_t column, int32_t dslY, lamp::Rgb source,
                      int alpha256, BlendMode blendMode) {
  if (dslY < 0 || dslY >= kCanvasHeightInt || alpha256 <= 0) {
    return;
  }
  const int16_t physX = static_cast<int16_t>(dslY);
  const int16_t physY = static_cast<int16_t>(column);
  const lamp::Rgb destination = frameBuffer.getPixel(physX, physY);
  lamp::Rgb result = blendColors(blendMode, destination, source);
  if (alpha256 < 256) {
    result = lamp::Rgb{lerpChannel(destination.r, result.r, alpha256), lerpChannel(destination.g, result.g, alpha256),
                       lerpChannel(destination.b, result.b, alpha256)};
  }
  frameBuffer.setPixel(physX, physY, result);
}

inline void setPixelContext(FixedPixelContext& context, int32_t column, int32_t dslY) {
  context.x = fixedFromInt(column);
  context.y = fixedFromInt(dslY);
  context.nx = context.x / kCanvasWidthInt;  // exact: the width is a power of two
  context.ny = (context.y + (kCanvasHeightInt - 1) / 2) / (kCanvasHeightInt - 1);
}

// Where a sprite begins, as a number that is precise and always fits an integer. On a round
// canvas any position is the same as one within it, on a flat one far away is out of sight.
inline float originOf(float x) {
  if (!lamp::config::kCanvasIsRound) return clampFloat(x, -kFarAway, kFarAway);
  return x - kCanvasWidth * std::floor(x / kCanvasWidth);
}

inline float valueAt(const std::vector<float>& values, int16_t index, float fallback) {
  return index < 0 ? fallback : values[static_cast<size_t>(index)];
}

// The part of the canvas a smooth layer can touch: its sprite and one cell of soft edge around
// it, a turned sprite within its diagonal. Columns are canvas columns; on a round canvas the
// window may cross the seam.
struct SmoothWindow {
  int32_t left = 0;
  int32_t top = 0;
  int32_t width = 0;
  int32_t height = 0;

  size_t cells() const { return static_cast<size_t>(width) * static_cast<size_t>(height); }

  // The number of a cell in the window, -1 outside of it. `column` is one that exists.
  int32_t indexOf(int32_t column, int32_t row) const {
    if (row < top || row >= top + height) return -1;
    int32_t across = column - left;
    if (lamp::config::kCanvasIsRound && across < 0) across += kCanvasWidthInt;
    return across >= 0 && across < width ? (row - top) * width + across : -1;
  }
};

SmoothWindow windowAround(float originX, float originY, const CompiledSprite& sprite, int32_t scale, bool rotated) {
  const float spanX = static_cast<float>(sprite.width * scale);
  const float spanY = static_cast<float>(sprite.height * scale);
  float fromX = originX;
  float fromY = clampFloat(originY, -kFarAway, kFarAway);
  float toX = fromX + spanX;
  float toY = fromY + spanY;
  if (rotated) {
    const float reach = 0.5f * std::sqrt(spanX * spanX + spanY * spanY) + 1.0f;
    fromX += spanX * 0.5f - reach;
    toX = fromX + 2.0f * reach;
    fromY += spanY * 0.5f - reach;
    toY = fromY + 2.0f * reach;
  }
  SmoothWindow window;
  const int32_t top = std::max<int32_t>(0, static_cast<int32_t>(std::floor(fromY)));
  const int32_t bottom = std::min<int32_t>(kCanvasHeightInt - 1, static_cast<int32_t>(std::floor(toY)) + 1);
  const int32_t first = static_cast<int32_t>(std::floor(fromX));
  const int32_t last = static_cast<int32_t>(std::floor(toX)) + 1;
  if (bottom < top) return window;
  if (lamp::config::kCanvasIsRound) {
    window.width = std::min<int32_t>(kCanvasWidthInt, last - first + 1);
    window.left = window.width == kCanvasWidthInt ? 0 : columnOf(first);
  } else {
    const int32_t left = std::max<int32_t>(0, first);
    const int32_t right = std::min<int32_t>(kCanvasWidthInt - 1, last);
    if (right < left) return window;
    window.left = left;
    window.width = right - left + 1;
  }
  window.top = top;
  window.height = bottom - top + 1;
  return window;
}

// Per-layer shading state: evaluates, in fixed point, the nodes that depend on the shaded pixel.
class LayerShader {
 public:
  LayerShader(const CompiledProgram& program, const CompiledLayer& layer, Fixed* values,
              FixedPixelContext& context, lamp::ScratchBuffer<Fixed>& xCache, lamp::ScratchBuffer<Fixed>& yCache,
              size_t shadedPixels)
      : program_(program), layer_(layer), values_(values), context_(context), xCache_(xCache), yCache_(yCache) {
    useCache_ = shadedPixels >= kAxisCacheThreshold && (!layer.xNodes.empty() || !layer.yNodes.empty());
    // Without room for the tables every pixel is worked out by itself: slower, but the same picture.
    useCache_ = useCache_ && xCache_.reserveForLong(layer.xNodes.size() * static_cast<size_t>(kCanvasWidthInt)) &&
                yCache_.reserveForLong(layer.yNodes.size() * static_cast<size_t>(kCanvasHeightInt));
    if (!useCache_) return;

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

  // Evaluates the layer's per-pixel nodes for a cell that is inside the canvas.
  void shade(int32_t column, int32_t dslY) {
    setPixelContext(context_, column, dslY);
    if (useCache_) {
      for (size_t i = 0; i < layer_.xNodes.size(); ++i) {
        values_[layer_.xNodes[i]] = xCache_[i * static_cast<size_t>(kCanvasWidthInt) + static_cast<size_t>(column)];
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
  lamp::ScratchBuffer<Fixed>& xCache_;
  lamp::ScratchBuffer<Fixed>& yCache_;
  bool useCache_ = false;
};

}  // namespace

bool Executor::prepareSmoothCells(size_t count) const {
  if (count <= smoothCells_.capacity()) return true;

  if (smallestRefusal_ != 0 && count >= smallestRefusal_) {
    if (retryInFrames_ != 0) return false;
    // This layer actually needs a larger window. At the retry, give back the old block first:
    // the heap may fit the new block alone but not alongside the old one. Try the smallest
    // refused size so a huge first layer cannot starve a smaller one later in the same frame.
    const size_t workingCount = smoothCells_.capacity();
    if (!smoothCells_.reserveForLong(smallestRefusal_)) {
      // The larger window does not fit even on its own. Reclaim the *previous size*, not
      // just the first small layer's size: a later medium layer must keep its soft edge.
      // Scratch has no live pixels between layers. If even the old size no longer fits,
      // reserve leaves the buffer empty and smaller layers can still try their own sizes.
      smoothCells_.reserveForLong(workingCount);
      retryInFrames_ = kRetryFrames;
      return false;
    }
    smallestRefusal_ = 0;
    if (count <= smoothCells_.capacity()) return true;
  }

  // On ordinary growth keep the working window unless its replacement fits. During a wait,
  // requests smaller than the last refusal may still succeed.
  lamp::ScratchBuffer<SmoothCell> replacement;
  if (!replacement.reserveForLong(count)) {
    smallestRefusal_ = count;
    if (retryInFrames_ == 0) retryInFrames_ = kRetryFrames;
    return false;
  }
  smoothCells_ = std::move(replacement);
  return true;
}

void Executor::releaseScratch() {
  xCache_.release();
  yCache_.release();
  smoothCells_.release();
  retryInFrames_ = 0;
  smallestRefusal_ = 0;
}

void Executor::render(const CompiledProgram& program, const ExecutionContext& context,
                      lamp::FrameBuffer& frameBuffer) const {
  if (retryInFrames_ != 0) --retryInFrames_;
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
  // at (0, 0), which is what layer-level properties (x, y, scale, ...) use. What depends on
  // the variable of a loop waits for its pass.
  for (size_t index = 0; index < nodes.size(); ++index) {
    if ((nodes[index].deps & kDepLoop) != 0) continue;
    values[index] = evaluateOp(nodes[index], values, pixelContext, hwRandom);
  }

  // Boundary pass: frame-level values that per-pixel shading reads are converted to fixed
  // point once per frame, reduced modulo the period their consumers are invariant under.
  for (size_t index = 0; index < nodes.size(); ++index) {
    const ExpressionNode& node = nodes[index];
    if (!node.boundary || (node.deps & kDepLoop) != 0) continue;
    fixed[index] = node.op == ExpressionOp::kConstant ? node.fixedConstant
                                                       : toFixed(reducePeriodic(values[index], node.modulus));
  }

  // The same two passes over the nodes that one pass of a loop changes.
  const auto startPass = [&](const CompiledLayer& layer, int16_t pass, const std::vector<int16_t>& changed) {
    if (changed.empty()) return;
    pixelContext.loop = static_cast<float>(layer.loopStart + pass * layer.loopStep);
    for (const int16_t index : changed) {
      const ExpressionNode& node = nodes[static_cast<size_t>(index)];
      values[index] = evaluateOp(node, values, pixelContext, hwRandom);
      if (node.boundary) fixed[index] = toFixed(reducePeriodic(values[index], node.modulus));
    }
  };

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
  RenderItem items[kMaxDrawnLayers + 1];
  size_t itemCount = 0;

  const auto collect = [&](size_t index, int16_t pass) {
    const CompiledLayer& layer = program.layers[index];
    if (layer.spriteIndex >= program.sprites.size() || itemCount >= static_cast<size_t>(kMaxDrawnLayers)) return;
    startPass(layer, pass, layer.orderNodes);
    if (valueAt(values_, layer.visibleExpression, 1.0f) <= 0.0f) return;
    items[itemCount].z = valueAt(values_, layer.zExpression, 0.0f);
    items[itemCount].layerIndex = static_cast<uint16_t>(index);
    items[itemCount].pass = pass;
    items[itemCount].isClock = false;
    ++itemCount;
  };
  for (size_t first = 0; first < program.layers.size(); first += program.layers[first].loopLayers) {
    const CompiledLayer& head = program.layers[first];
    for (int16_t pass = 0; pass < head.passes; ++pass) {
      for (size_t index = first; index < first + head.loopLayers; ++index) collect(index, pass);
    }
  }

  if (program.clockConfig.enabled && context.clockOverlay != nullptr &&
      !context.currentTime.empty()) {
    items[itemCount].z = valueAt(values_, program.clockConfig.zExpression, 1.0f);
    items[itemCount].layerIndex = 0;
    items[itemCount].pass = 0;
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
      context.clockOverlay->render(context.currentTime, frameBuffer, context.nowMs,
                                   context.temperatureC, context.humidityPercent, context.sensorAvailable,
                                   program.clockConfig.blendMode, alpha);
      continue;
    }

    const CompiledLayer& layer = program.layers[item.layerIndex];
    const CompiledSprite& sprite = program.sprites[layer.spriteIndex];
    startPass(layer, item.pass, layer.passNodes);

    const bool alphaPerPixel =
        layer.alphaExpression >= 0 && nodes[static_cast<size_t>(layer.alphaExpression)].perPixel;
    const int layerAlpha256 = alphaPerPixel ? 256 : floatToAlpha256(valueAt(values_, layer.alphaExpression, 1.0f));
    if (layerAlpha256 <= 0) continue;
    const bool colorPerPixel = layer.hasPerPixelShading();
    const lamp::Rgb flatColor = colorPerPixel ? lamp::Rgb{0, 0, 0} : resolveColor(layer.color, values);

    const float layerX = originOf(valueAt(values_, layer.xExpression, 0.0f));
    const float layerY = valueAt(values_, layer.yExpression, 0.0f);
    const int32_t scale = std::max<int32_t>(1, static_cast<int32_t>(std::lround(valueAt(values_, layer.scaleExpression, 1.0f))));
    float rotation = valueAt(values_, layer.rotationExpression, 0.0f);
    // Keep libm trig on the fast path by reducing the angle first.
    rotation -= kTwoPi * std::floor(rotation / kTwoPi);
    const bool rotated = rotation != 0.0f;
    const float cosRotation = rotated ? std::cos(rotation) : 1.0f;
    const float sinRotation = rotated ? std::sin(rotation) : 0.0f;

    int frameIndex = 0;
    if (sprite.frameCount > 1 && layer.frameExpression >= 0) {
      frameIndex = static_cast<int>(std::floor(values[layer.frameExpression])) % sprite.frameCount;
      if (frameIndex < 0) frameIndex += sprite.frameCount;
    }
    const uint8_t* const cells = sprite.frame(frameIndex);

    size_t shadedPixels = 0;
    if (colorPerPixel) {
      const uint8_t* const end = cells + static_cast<size_t>(sprite.width) * static_cast<size_t>(sprite.height);
      shadedPixels = static_cast<size_t>(end - cells - std::count(cells, end, kEmptyCell)) *
                     static_cast<size_t>(scale) * static_cast<size_t>(scale);
    }
    LayerShader shader(program, layer, fixed, fixedContext, xCache_, yCache_, shadedPixels);
    const auto shadedAlpha256 = [&]() {
      return fixedToAlpha256(fixed[static_cast<size_t>(layer.alphaExpression)]);
    };

    // Without room to gather soft edges the sprite lies on whole pixels, and the picture goes on.
    const bool wantsSmooth = valueAt(values_, layer.smoothExpression, 0.0f) != 0.0f;
    const SmoothWindow window =
        wantsSmooth ? windowAround(layerX, layerY, sprite, scale, rotated) : SmoothWindow{};
    const bool smooth = wantsSmooth && prepareSmoothCells(window.cells());
    const float originX = smooth ? layerX : static_cast<float>(std::lround(layerX));
    const float originY = smooth ? layerY : static_cast<float>(std::lround(layerY));
    const float centerX = originX + static_cast<float>(sprite.width * scale) * 0.5f;
    const float centerY = originY + static_cast<float>(sprite.height * scale) * 0.5f;

    // How a sprite pixel spreads over the four cells it lies on.
    int32_t gridX = 0;
    int32_t gridY = 0;
    float weights[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    const auto place = [&](float x, float y) {
      const float floorX = std::floor(x);
      const float floorY = std::floor(y);
      const float fracX = x - floorX;
      const float fracY = y - floorY;
      gridX = static_cast<int32_t>(floorX);
      gridY = static_cast<int32_t>(floorY);
      weights[0] = (1.0f - fracX) * (1.0f - fracY);
      weights[1] = fracX * (1.0f - fracY);
      weights[2] = (1.0f - fracX) * fracY;
      weights[3] = fracX * fracY;
    };

    const auto splat = [&](int32_t baseX, int32_t baseY, uint8_t cellCode) {
      for (int corner = 0; corner < 4; ++corner) {
        const float weight = weights[corner];
        if (weight < 0.002f) continue;
        const int32_t cellX = columnOf(baseX + (corner & 1));
        const int32_t cellIndex = cellX < 0 ? -1 : window.indexOf(cellX, baseY + (corner >> 1));
        if (cellIndex < 0) continue;
        SmoothCell& cell = smoothCells_[static_cast<size_t>(cellIndex)];
        cell.weight += weight;
        if (cellCode >= kFirstPaletteCell) {
          const lamp::Rgb& own = sprite.palette[static_cast<size_t>(cellCode - kFirstPaletteCell)];
          cell.r += static_cast<float>(own.r) * weight;
          cell.g += static_cast<float>(own.g) * weight;
          cell.b += static_cast<float>(own.b) * weight;
          cell.paletteWeight += weight;
        }
      }
    };

    const auto paint = [&](int32_t x, int32_t y, uint8_t cellCode) {
      const int32_t column = columnOf(x);
      if (column < 0 || y < 0 || y >= kCanvasHeightInt) return;
      lamp::Rgb source = flatColor;
      int alpha256 = layerAlpha256;
      const bool ownColor = cellCode >= kFirstPaletteCell;
      if (colorPerPixel && (alphaPerPixel || !ownColor)) {
        shader.shade(column, y);
        if (!ownColor) source = resolveColorFixed(layer.color, fixed);
        if (alphaPerPixel) alpha256 = shadedAlpha256();
      }
      if (ownColor) source = sprite.palette[static_cast<size_t>(cellCode - kFirstPaletteCell)];
      paintCell(frameBuffer, column, y, source, alpha256, layer.blendMode);
    };

    // Not turned, a sprite lies on the grid as a whole: one position is worked out for all of
    // its pixels, and the rest is counting. The chip has no FPU, so this is most of the frame.
    if (!rotated) place(originX, originY);
    const int32_t spriteX = gridX;
    const int32_t spriteY = gridY;

    const uint8_t* cell = cells;
    for (int32_t row = 0; row < sprite.height; ++row) {
      for (int32_t column = 0; column < sprite.width; ++column, ++cell) {
        if (*cell == kEmptyCell) continue;
        for (int32_t scaledY = row * scale; scaledY < (row + 1) * scale; ++scaledY) {
          if (!rotated && (spriteY + scaledY < -1 || spriteY + scaledY >= kCanvasHeightInt)) continue;
          for (int32_t scaledX = column * scale; scaledX < (column + 1) * scale; ++scaledX) {
            if (!rotated) {
              if (smooth) {
                splat(spriteX + scaledX, spriteY + scaledY, *cell);
              } else {
                paint(spriteX + scaledX, spriteY + scaledY, *cell);
              }
              continue;
            }
            const float offsetX = originX + static_cast<float>(scaledX) + 0.5f - centerX;
            const float offsetY = originY + static_cast<float>(scaledY) + 0.5f - centerY;
            const float targetX = centerX + offsetX * cosRotation - offsetY * sinRotation - 0.5f;
            const float targetY = centerY + offsetX * sinRotation + offsetY * cosRotation - 0.5f;
            if (smooth) {
              place(targetX, targetY);
              splat(gridX, gridY, *cell);
            } else {
              paint(static_cast<int32_t>(std::lround(targetX)), static_cast<int32_t>(std::lround(targetY)), *cell);
            }
          }
        }
      }
    }

    if (!smooth) continue;

    // Composite the accumulated coverage once per touched cell, and leave the cells empty.
    for (size_t cellIndex = 0; cellIndex < window.cells(); ++cellIndex) {
      SmoothCell& cell = smoothCells_[cellIndex];
      if (cell.weight == 0.0f) continue;
      const int32_t cellX = columnOf(window.left + static_cast<int32_t>(cellIndex) % window.width);
      const int32_t cellY = window.top + static_cast<int32_t>(cellIndex) / window.width;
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
