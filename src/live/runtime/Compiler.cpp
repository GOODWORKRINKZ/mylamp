#include "live/runtime/Compiler.h"

#include <ctype.h>

#include <algorithm>
#include <cmath>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "AppConfig.h"
#include "live/runtime/ExpressionEval.h"
#include "live/runtime/PixelFont.h"

namespace lamp::live::runtime {

namespace {

lamp::live::Diagnostic makeDiagnostic(uint32_t line, const std::string& message) {
  lamp::live::Diagnostic diagnostic;
  diagnostic.line = line;
  diagnostic.column = 0;
  diagnostic.message = message;
  return diagnostic;
}

std::string trim(const std::string& text) {
  const std::string whitespace = " \t\r\n";
  const std::string::size_type start = text.find_first_not_of(whitespace);
  if (start == std::string::npos) {
    return "";
  }
  const std::string::size_type end = text.find_last_not_of(whitespace);
  return text.substr(start, end - start + 1U);
}

// Parses an integer literal without exceptions (std::stoi throws on overflow).
bool parseIntegerLiteral(const std::string& text, int& value) {
  if (text.empty()) return false;
  errno = 0;
  char* end = nullptr;
  const long parsed = std::strtol(text.c_str(), &end, 10);
  if (end == text.c_str() || *end != '\0' || errno == ERANGE) return false;
  if (parsed < -100000L || parsed > 100000L) return false;
  value = static_cast<int>(parsed);
  return true;
}

// Recursive-descent expression compiler producing a flat postorder node list.
//
// Every node is appended after its children, so the executor can evaluate the whole
// list front-to-back without recursion. Pure sub-trees made only of constants are
// folded at compile time, and each node carries a `perPixel` flag telling the
// executor whether it has to be re-evaluated for every shaded pixel.
class ExpressionCompiler {
 public:
  explicit ExpressionCompiler(std::vector<ExpressionNode>& nodes) : nodes_(nodes) {}

  void bindLoopVariable(const std::string& name, float value) {
    loopVariable_ = name;
    loopValue_ = value;
  }

  void clearLoopVariable() { loopVariable_.clear(); }

  bool compile(const std::string& expression, int16_t& rootIndex,
               std::vector<lamp::live::Diagnostic>& diagnostics, uint32_t sourceLine = 0) {
    input_ = expression;
    position_ = 0;
    depth_ = 0;
    sourceLine_ = sourceLine;
    skipWhitespace();
    if (!parseBinary(1, rootIndex, diagnostics)) {
      return false;
    }
    skipWhitespace();
    if (position_ != input_.size()) {
      diagnostics.push_back(makeDiagnostic(sourceLine_, "Не удалось разобрать выражение: " + expression));
      return false;
    }
    return true;
  }

 private:
  struct BinaryOperator {
    ExpressionOp op;
    int precedence;
    int length;
  };

  bool peekBinaryOperator(BinaryOperator& result) const {
    if (position_ >= input_.size()) return false;
    const char c0 = input_[position_];
    const char c1 = position_ + 1 < input_.size() ? input_[position_ + 1] : '\0';
    if (c0 == '|' && c1 == '|') { result = {ExpressionOp::kOr, 1, 2}; return true; }
    if (c0 == '&' && c1 == '&') { result = {ExpressionOp::kAnd, 2, 2}; return true; }
    if (c0 == '=' && c1 == '=') { result = {ExpressionOp::kEq, 3, 2}; return true; }
    if (c0 == '!' && c1 == '=') { result = {ExpressionOp::kNeq, 3, 2}; return true; }
    if (c0 == '<' && c1 == '=') { result = {ExpressionOp::kLte, 3, 2}; return true; }
    if (c0 == '>' && c1 == '=') { result = {ExpressionOp::kGte, 3, 2}; return true; }
    if (c0 == '<') { result = {ExpressionOp::kLt, 3, 1}; return true; }
    if (c0 == '>') { result = {ExpressionOp::kGt, 3, 1}; return true; }
    if (c0 == '+') { result = {ExpressionOp::kAdd, 4, 1}; return true; }
    if (c0 == '-') { result = {ExpressionOp::kSubtract, 4, 1}; return true; }
    if (c0 == '*') { result = {ExpressionOp::kMultiply, 5, 1}; return true; }
    if (c0 == '/') { result = {ExpressionOp::kDivide, 5, 1}; return true; }
    if (c0 == '%') { result = {ExpressionOp::kModulo, 5, 1}; return true; }
    return false;
  }

  bool parseBinary(int minPrecedence, int16_t& index, std::vector<lamp::live::Diagnostic>& diagnostics) {
    if (!parseUnary(index, diagnostics)) {
      return false;
    }
    while (true) {
      skipWhitespace();
      BinaryOperator op;
      if (!peekBinaryOperator(op) || op.precedence < minPrecedence) {
        return true;
      }
      position_ += static_cast<size_t>(op.length);
      int16_t rhs = -1;
      if (!parseBinary(op.precedence + 1, rhs, diagnostics)) {
        return false;
      }
      ExpressionNode node;
      node.op = op.op;
      node.children[0] = index;
      node.children[1] = rhs;
      index = appendNode(node);
    }
  }

  bool parseUnary(int16_t& index, std::vector<lamp::live::Diagnostic>& diagnostics) {
    skipWhitespace();
    if (match('!')) {
      int16_t child = -1;
      if (!parseUnary(child, diagnostics)) return false;
      ExpressionNode node;
      node.op = ExpressionOp::kNot;
      node.children[0] = child;
      index = appendNode(node);
      return true;
    }
    if (match('-')) {
      int16_t child = -1;
      if (!parseUnary(child, diagnostics)) return false;
      ExpressionNode node;
      node.op = ExpressionOp::kNegate;
      node.children[0] = child;
      index = appendNode(node);
      return true;
    }
    if (match('+')) {
      return parseUnary(index, diagnostics);
    }
    return parsePrimary(index, diagnostics);
  }

  bool enterNesting(std::vector<lamp::live::Diagnostic>& diagnostics) {
    if (++depth_ > lamp::config::kMaxExpressionDepth) {
      diagnostics.push_back(makeDiagnostic(
          sourceLine_, "Слишком глубокая вложенность выражения (максимум " +
                           std::to_string(lamp::config::kMaxExpressionDepth) + ")"));
      return false;
    }
    return true;
  }

  bool parsePrimary(int16_t& index, std::vector<lamp::live::Diagnostic>& diagnostics) {
    skipWhitespace();
    if (match('(')) {
      if (!enterNesting(diagnostics)) return false;
      if (!parseBinary(1, index, diagnostics)) {
        return false;
      }
      skipWhitespace();
      if (!match(')')) {
        diagnostics.push_back(makeDiagnostic(sourceLine_, "Ожидалась закрывающая скобка"));
        return false;
      }
      --depth_;
      return true;
    }

    if (position_ < input_.size() && (isdigit(static_cast<unsigned char>(input_[position_])) ||
                                      input_[position_] == '.')) {
      return parseNumber(index);
    }

    return parseIdentifier(index, diagnostics);
  }

  bool parseNumber(int16_t& index) {
    const size_t start = position_;
    while (position_ < input_.size() &&
           (isdigit(static_cast<unsigned char>(input_[position_])) || input_[position_] == '.')) {
      ++position_;
    }

    ExpressionNode node;
    node.op = ExpressionOp::kConstant;
    node.constant = static_cast<float>(std::atof(input_.substr(start, position_ - start).c_str()));
    index = appendNode(node);
    return true;
  }

  bool parseIdentifier(int16_t& index, std::vector<lamp::live::Diagnostic>& diagnostics) {
    skipWhitespace();
    const size_t start = position_;
    while (position_ < input_.size() &&
           (isalnum(static_cast<unsigned char>(input_[position_])) || input_[position_] == '_')) {
      ++position_;
    }

    if (start == position_) {
      diagnostics.push_back(makeDiagnostic(sourceLine_, "Ожидалось выражение"));
      return false;
    }

    const std::string name = input_.substr(start, position_ - start);
    skipWhitespace();
    if (match('(')) {
      if (!enterNesting(diagnostics)) return false;
      int16_t arguments[4] = {-1, -1, -1, -1};
      size_t argumentCount = 0;
      skipWhitespace();
      if (!match(')')) {
        while (true) {
          int16_t argument = -1;
          if (!parseBinary(1, argument, diagnostics)) {
            return false;
          }
          if (argumentCount >= 4U) {
            diagnostics.push_back(makeDiagnostic(sourceLine_, "Слишком много аргументов у функции " + name));
            return false;
          }
          arguments[argumentCount++] = argument;
          skipWhitespace();
          if (match(')')) {
            break;
          }
          if (!match(',')) {
            diagnostics.push_back(makeDiagnostic(sourceLine_, "Ожидалась запятая в списке аргументов"));
            return false;
          }
        }
      }
      --depth_;
      return buildFunction(name, arguments, argumentCount, index, diagnostics);
    }

    ExpressionNode node;
    if (!loopVariable_.empty() && name == loopVariable_) {
      node.op = ExpressionOp::kConstant;
      node.constant = loopValue_;
    } else if (name == "t") {
      node.op = ExpressionOp::kTime;
    } else if (name == "dt") {
      node.op = ExpressionOp::kDeltaTime;
    } else if (name == "x") {
      node.op = ExpressionOp::kCoordX;
    } else if (name == "y") {
      node.op = ExpressionOp::kCoordY;
    } else if (name == "nx") {
      node.op = ExpressionOp::kCoordNx;
    } else if (name == "ny") {
      node.op = ExpressionOp::kCoordNy;
    } else if (name == "pi") {
      node.op = ExpressionOp::kConstant;
      node.constant = kPi;
    } else if (name == "w") {
      node.op = ExpressionOp::kConstant;
      node.constant = kCanvasWidth;
    } else if (name == "h") {
      node.op = ExpressionOp::kConstant;
      node.constant = kCanvasHeight;
    } else {
      diagnostics.push_back(makeDiagnostic(sourceLine_, "Неизвестный идентификатор: " + name));
      return false;
    }

    index = appendNode(node);
    return true;
  }

  bool buildFunction(const std::string& name, const int16_t* arguments, size_t count, int16_t& index,
                     std::vector<lamp::live::Diagnostic>& diagnostics) {
    struct FunctionSpec {
      const char* name;
      ExpressionOp op;
      size_t minArgs;
      size_t maxArgs;
    };
    static const FunctionSpec kFunctions[] = {
        {"temp", ExpressionOp::kTemperature, 0, 0},
        {"humidity", ExpressionOp::kHumidity, 0, 0},
        {"sin", ExpressionOp::kSin, 1, 1},
        {"cos", ExpressionOp::kCos, 1, 1},
        {"abs", ExpressionOp::kAbs, 1, 1},
        {"min", ExpressionOp::kMin, 2, 2},
        {"max", ExpressionOp::kMax, 2, 2},
        {"clamp", ExpressionOp::kClamp, 3, 3},
        {"mix", ExpressionOp::kMix, 3, 3},
        {"lerp", ExpressionOp::kMix, 3, 3},
        {"smoothstep", ExpressionOp::kSmoothstep, 3, 3},
        {"floor", ExpressionOp::kFloor, 1, 1},
        {"fract", ExpressionOp::kFract, 1, 1},
        {"sqrt", ExpressionOp::kSqrt, 1, 1},
        {"pow", ExpressionOp::kPow, 2, 2},
        {"fmod", ExpressionOp::kModulo, 2, 2},
        {"step", ExpressionOp::kStep, 2, 2},
        {"tri", ExpressionOp::kTri, 1, 1},
        {"ease", ExpressionOp::kEase, 1, 1},
        {"noise", ExpressionOp::kNoise, 1, 3},
        {"dist", ExpressionOp::kDist, 4, 4},
        {"random", ExpressionOp::kRandom, 1, 1},
        {"randf", ExpressionOp::kRandf, 1, 1},
        {"if", ExpressionOp::kIf, 3, 3},
    };

    for (const FunctionSpec& spec : kFunctions) {
      if (name != spec.name) continue;
      if (count < spec.minArgs || count > spec.maxArgs) {
        std::string expected = spec.minArgs == spec.maxArgs
                                   ? std::to_string(spec.minArgs)
                                   : std::to_string(spec.minArgs) + "-" + std::to_string(spec.maxArgs);
        diagnostics.push_back(makeDiagnostic(
            sourceLine_, "Функция " + name + " ожидает аргументов: " + expected));
        return false;
      }
      ExpressionNode node;
      node.op = spec.op;
      for (size_t i = 0; i < count; ++i) {
        node.children[i] = arguments[i];
      }
      // noise(x) / noise(x, y): missing coordinates default to 0 (no child → 0).
      index = appendNode(node);
      return true;
    }

    diagnostics.push_back(makeDiagnostic(sourceLine_, "Неизвестная функция: " + name));
    return false;
  }

  void skipWhitespace() {
    while (position_ < input_.size() &&
           (input_[position_] == ' ' || input_[position_] == '\t' || input_[position_] == '\r')) {
      ++position_;
    }
  }

  bool match(char ch) {
    if (position_ >= input_.size() || input_[position_] != ch) {
      return false;
    }
    ++position_;
    return true;
  }

  static bool sameNode(const ExpressionNode& a, const ExpressionNode& b) {
    if (a.op != b.op) return false;
    for (int slot = 0; slot < 4; ++slot) {
      if (a.children[slot] != b.children[slot]) return false;
    }
    if (a.op != ExpressionOp::kConstant) return true;
    uint32_t bitsA = 0;
    uint32_t bitsB = 0;
    std::memcpy(&bitsA, &a.constant, sizeof(bitsA));
    std::memcpy(&bitsB, &b.constant, sizeof(bitsB));
    return bitsA == bitsB;
  }

  static uint32_t hashNode(const ExpressionNode& node) {
    uint32_t hash = static_cast<uint32_t>(node.op) * 2654435761U;
    for (int slot = 0; slot < 4; ++slot) {
      hash = (hash ^ static_cast<uint32_t>(static_cast<int32_t>(node.children[slot]) + 7)) * 16777619U;
    }
    if (node.op == ExpressionOp::kConstant) {
      uint32_t bits = 0;
      std::memcpy(&bits, &node.constant, sizeof(bits));
      hash = (hash ^ bits) * 16777619U;
    }
    return hash;
  }

  // Returns the index of an identical, still valid node or -1.
  int16_t findExisting(const ExpressionNode& node) const {
    const auto range = seen_.equal_range(hashNode(node));
    for (auto it = range.first; it != range.second; ++it) {
      const int16_t index = it->second;
      if (static_cast<size_t>(index) < nodes_.size() && sameNode(nodes_[static_cast<size_t>(index)], node)) {
        return index;
      }
    }
    return -1;
  }

  int16_t pushNode(const ExpressionNode& node) {
    nodes_.push_back(node);
    const int16_t index = static_cast<int16_t>(nodes_.size() - 1);
    seen_.emplace(hashNode(node), index);
    return index;
  }

  // Appends a node: computes dependency flags, folds constant sub-trees and reuses an
  // identical pure sub-tree when one already exists (common subexpression elimination).
  int16_t appendNode(ExpressionNode node) {
    uint8_t deps = leafDependencies(node.op);
    bool foldable = node.op != ExpressionOp::kConstant && !isContextLeaf(node.op);
    size_t childCount = 0;
    for (int slot = 0; slot < 4; ++slot) {
      const int16_t childIndex = node.children[slot];
      if (childIndex < 0) continue;
      ++childCount;
      const ExpressionNode& child = nodes_[static_cast<size_t>(childIndex)];
      deps |= child.deps;
      if (child.op != ExpressionOp::kConstant) foldable = false;
    }
    node.deps = deps;
    node.perPixel = deps != kDepNone;

    if (foldable && childCount > 0) {
      float scratch[4] = {0.0f, 0.0f, 0.0f, 0.0f};
      ExpressionNode local = node;
      int slotIndex = 0;
      for (int slot = 0; slot < 4; ++slot) {
        const int16_t childIndex = node.children[slot];
        if (childIndex < 0) continue;
        scratch[slotIndex] = nodes_[static_cast<size_t>(childIndex)].constant;
        local.children[slot] = static_cast<int16_t>(slotIndex);
        ++slotIndex;
      }
      const PixelContext emptyContext;
      const float folded = evaluateOp(local, scratch, emptyContext, []() { return 0U; });
      // The constant children stay in the list: with CSE they may already be referenced by
      // earlier expressions, and an unused constant costs one load per frame.
      ExpressionNode constant;
      constant.op = ExpressionOp::kConstant;
      constant.constant = folded;
      constant.fixedConstant = toFixed(folded);
      const int16_t existing = findExisting(constant);
      return existing >= 0 ? existing : pushNode(constant);
    }

    if (node.op == ExpressionOp::kConstant) {
      node.fixedConstant = toFixed(node.constant);
    }
    if (!isRandomOp(node.op)) {
      const int16_t existing = findExisting(node);
      if (existing >= 0) return existing;
    }
    return pushNode(node);
  }

  std::vector<ExpressionNode>& nodes_;
  std::unordered_multimap<uint32_t, int16_t> seen_;
  std::string input_;
  size_t position_ = 0;
  int depth_ = 0;
  uint32_t sourceLine_ = 0;
  std::string loopVariable_;
  float loopValue_ = 0.0f;
};

bool compileBlendMode(const std::string& modeText, BlendMode& blendMode,
                      std::vector<lamp::live::Diagnostic>& diagnostics, uint32_t sourceLine = 0) {
  const std::string trimmed = trim(modeText);
  if (trimmed.empty() || trimmed == "normal") {
    blendMode = BlendMode::kNormal;
    return true;
  }
  if (trimmed == "add") {
    blendMode = BlendMode::kAdd;
    return true;
  }
  if (trimmed == "multiply") {
    blendMode = BlendMode::kMultiply;
    return true;
  }
  if (trimmed == "screen") {
    blendMode = BlendMode::kScreen;
    return true;
  }

  diagnostics.push_back(makeDiagnostic(sourceLine, "Поддерживаются blend режимы: normal, add, multiply, screen"));
  return false;
}

bool splitArguments(const std::string& text, std::vector<std::string>& arguments) {
  int depth = 0;
  size_t start = 0;
  for (size_t index = 0; index < text.size(); ++index) {
    const char ch = text[index];
    if (ch == '(') {
      ++depth;
    } else if (ch == ')') {
      --depth;
    } else if (ch == ',' && depth == 0) {
      arguments.push_back(trim(text.substr(start, index - start)));
      start = index + 1U;
    }
  }

  if (depth != 0) {
    return false;
  }

  arguments.push_back(trim(text.substr(start)));
  return true;
}

bool compileColor(const std::string& expression, ExpressionCompiler& compiler, CompiledColor& color,
                  std::vector<lamp::live::Diagnostic>& diagnostics, uint32_t sourceLine = 0) {
  const std::string trimmed = trim(expression);
  if ((trimmed.rfind("rgb(", 0) != 0 && trimmed.rfind("hsv(", 0) != 0) || trimmed.back() != ')') {
    diagnostics.push_back(makeDiagnostic(sourceLine, "Поддерживаются только rgb(...) и hsv(...)"));
    return false;
  }

  color.model = trimmed.rfind("rgb(", 0) == 0 ? ColorModel::kRgb : ColorModel::kHsv;
  const std::string argsText = trimmed.substr(4, trimmed.size() - 5U);
  std::vector<std::string> arguments;
  if (!splitArguments(argsText, arguments) || arguments.size() != 3U) {
    diagnostics.push_back(makeDiagnostic(sourceLine, "Ожидалось три аргумента цвета"));
    return false;
  }

  for (size_t index = 0; index < 3U; ++index) {
    if (!compiler.compile(arguments[index], color.channels[index], diagnostics, sourceLine)) {
      return false;
    }
  }

  return true;
}

// Evaluates a constant color expression (palette entries) with the same rules as layer colors.
bool evaluateStaticColor(const std::string& expression, lamp::Rgb& rgb,
                         std::vector<lamp::live::Diagnostic>& diagnostics, uint32_t sourceLine) {
  std::vector<ExpressionNode> scratch;
  ExpressionCompiler compiler(scratch);
  CompiledColor color;
  if (!compileColor(expression, compiler, color, diagnostics, sourceLine)) {
    return false;
  }
  std::vector<float> values(scratch.size(), 0.0f);
  const PixelContext context;
  for (size_t i = 0; i < scratch.size(); ++i) {
    values[i] = evaluateOp(scratch[i], values.data(), context, []() { return 0U; });
  }
  rgb = resolveColor(color, values.data());
  return true;
}

bool compileSprite(const lamp::live::dsl::SpriteDeclaration& sprite,
                   const lamp::live::dsl::Program& program, CompiledSprite& compiledSprite,
                   std::vector<lamp::live::Diagnostic>& diagnostics) {
  compiledSprite.name = sprite.name;

  // Resolve palette colors once.
  std::unordered_map<char, lamp::Rgb> paletteColors;
  if (!sprite.paletteName.empty()) {
    const lamp::live::dsl::PaletteDeclaration* palette = nullptr;
    for (const auto& candidate : program.palettes) {
      if (candidate.name == sprite.paletteName) {
        palette = &candidate;
        break;
      }
    }
    if (palette == nullptr) {
      diagnostics.push_back(makeDiagnostic(0, "Не найдена палитра: " + sprite.paletteName));
      return false;
    }
    compiledSprite.hasPalette = true;
    for (const auto& entry : palette->entries) {
      lamp::Rgb rgb{255, 255, 255};
      if (!evaluateStaticColor(entry.colorExpression, rgb, diagnostics, 0)) {
        return false;
      }
      paletteColors[entry.key] = rgb;
    }
  }

  const auto parseBitmap = [&](const std::string& bitmap, std::vector<CompiledSpritePixel>& pixels,
                               int16_t& width, int16_t& height) {
    int16_t y = 0;
    int16_t maxWidth = 0;
    int16_t lineWidth = 0;
    for (char ch : bitmap) {
      if (ch == '\n') {
        maxWidth = std::max(maxWidth, lineWidth);
        ++y;
        lineWidth = 0;
        continue;
      }
      const int16_t x = lineWidth;
      ++lineWidth;
      if (ch != '.' && ch != ' ' && ch != '\t') {
        CompiledSpritePixel pixel;
        pixel.x = x;
        pixel.y = y;
        if (!paletteColors.empty()) {
          const auto it = paletteColors.find(ch);
          if (it != paletteColors.end()) {
            pixel.pr = it->second.r;
            pixel.pg = it->second.g;
            pixel.pb = it->second.b;
            pixel.hasPixelColor = true;
          }
        }
        pixels.push_back(pixel);
      }
    }
    maxWidth = std::max(maxWidth, lineWidth);
    width = std::max(width, maxWidth);
    height = std::max(height, static_cast<int16_t>(y + 1));
  };

  if (!sprite.frames.empty()) {
    for (const lamp::live::dsl::SpriteFrameDeclaration& frame : sprite.frames) {
      std::vector<CompiledSpritePixel> framePixels;
      parseBitmap(frame.bitmap, framePixels, compiledSprite.width, compiledSprite.height);
      compiledSprite.frames.push_back(std::move(framePixels));
    }
    compiledSprite.pixels = compiledSprite.frames[0];
  } else {
    parseBitmap(sprite.bitmap, compiledSprite.pixels, compiledSprite.width, compiledSprite.height);
  }

  return true;
}

CompiledSprite compileText(const lamp::live::dsl::TextDeclaration& text) {
  CompiledSprite compiledSprite;
  compiledSprite.name = text.name;

  int16_t cursorX = 0;
  size_t pos = 0;
  while (pos < text.content.size()) {
    const uint16_t codepoint = decodeUtf8Char(text.content, pos);
    const FontGlyph* glyph = getFontGlyph(codepoint);
    if (!glyph) {
      cursorX += kFontGlyphWidth + kFontCharSpacing;
      continue;
    }

    for (int16_t row = 0; row < kFontGlyphHeight; ++row) {
      for (int16_t col = 0; col < kFontGlyphWidth; ++col) {
        if (glyph->rows[row] & (1 << (kFontGlyphWidth - 1 - col))) {
          CompiledSpritePixel pixel;
          pixel.x = cursorX + col;
          pixel.y = row;
          compiledSprite.pixels.push_back(pixel);
        }
      }
    }

    cursorX += kFontGlyphWidth + kFontCharSpacing;
  }

  compiledSprite.width = cursorX > 0
                             ? static_cast<int16_t>(cursorX - kFontCharSpacing)
                             : 0;
  compiledSprite.height = kFontGlyphHeight;
  return compiledSprite;
}

// Collects per-pixel nodes reachable from `root` into the layer's shading lists, split by
// what they depend on: x only, y only, or both/random. `seen` is shared across roots.
void collectShadingNodes(const std::vector<ExpressionNode>& nodes, int16_t root, CompiledLayer& layer,
                         std::vector<uint8_t>& seen) {
  if (root < 0 || static_cast<size_t>(root) >= nodes.size() || !nodes[static_cast<size_t>(root)].perPixel) {
    return;
  }
  std::vector<int16_t> stack;
  stack.push_back(root);
  while (!stack.empty()) {
    const int16_t index = stack.back();
    stack.pop_back();
    if (index < 0) continue;
    const ExpressionNode& node = nodes[static_cast<size_t>(index)];
    if (!node.perPixel || seen[static_cast<size_t>(index)]) continue;
    seen[static_cast<size_t>(index)] = 1;
    if (node.deps == kDepX) {
      layer.xNodes.push_back(index);
    } else if (node.deps == kDepY) {
      layer.yNodes.push_back(index);
    } else {
      layer.pixelNodes.push_back(index);
    }
    for (int slot = 0; slot < 4; ++slot) {
      if (node.children[slot] >= 0) stack.push_back(node.children[slot]);
    }
  }
}

bool compileExpressionOrDefault(ExpressionCompiler& compiler, const std::string& expression,
                                const char* fallback, int16_t& target,
                                std::vector<lamp::live::Diagnostic>& diagnostics, uint32_t line) {
  return compiler.compile(expression.empty() ? fallback : expression, target, diagnostics, line);
}

bool compileLayer(const lamp::live::dsl::LayerDeclaration& layer, const std::string& nameSuffix,
                  CompiledProgram& compiled,
                  const std::unordered_map<std::string, size_t>& spriteIndexByName,
                  ExpressionCompiler& compiler, std::vector<lamp::live::Diagnostic>& diagnostics) {
  CompiledLayer compiledLayer;
  compiledLayer.name = layer.name + nameSuffix;

  const auto spriteIt = spriteIndexByName.find(layer.spriteName);
  if (spriteIt == spriteIndexByName.end()) {
    diagnostics.push_back(makeDiagnostic(layer.useLine,
        layer.spriteName.empty() ? "В слое " + layer.name + " не указан use <sprite>"
                                 : "Не найден sprite: " + layer.spriteName));
    return false;
  }
  compiledLayer.spriteIndex = static_cast<uint16_t>(spriteIt->second);

  if (!compileColor(layer.colorExpression.empty() ? "rgb(255, 255, 255)" : layer.colorExpression,
                    compiler, compiledLayer.color, diagnostics, layer.colorLine)) {
    return false;
  }
  if (!compileBlendMode(layer.blendMode, compiledLayer.blendMode, diagnostics, layer.blendLine)) {
    return false;
  }
  if (!compileExpressionOrDefault(compiler, layer.xExpression, "0", compiledLayer.xExpression, diagnostics,
                                  layer.xLine) ||
      !compileExpressionOrDefault(compiler, layer.yExpression, "0", compiledLayer.yExpression, diagnostics,
                                  layer.yLine) ||
      !compileExpressionOrDefault(compiler, layer.scaleExpression, "1", compiledLayer.scaleExpression,
                                  diagnostics, layer.scaleLine) ||
      !compileExpressionOrDefault(compiler, layer.rotationExpression, "0", compiledLayer.rotationExpression,
                                  diagnostics, layer.rotationLine) ||
      !compileExpressionOrDefault(compiler, layer.visibleExpression, "1", compiledLayer.visibleExpression,
                                  diagnostics, layer.visibleLine)) {
    return false;
  }

  if (!layer.frameExpression.empty() &&
      !compiler.compile(layer.frameExpression, compiledLayer.frameExpression, diagnostics, layer.frameLine)) {
    return false;
  }
  if (!layer.zExpression.empty() &&
      !compiler.compile(layer.zExpression, compiledLayer.zExpression, diagnostics, layer.zLine)) {
    return false;
  }
  if (!layer.alphaExpression.empty() &&
      !compiler.compile(layer.alphaExpression, compiledLayer.alphaExpression, diagnostics, layer.alphaLine)) {
    return false;
  }
  if (!layer.smoothExpression.empty()) {
    int16_t smoothIndex = -1;
    if (!compiler.compile(layer.smoothExpression, smoothIndex, diagnostics, layer.smoothLine)) {
      return false;
    }
    const ExpressionNode& node = compiled.expressions[static_cast<size_t>(smoothIndex)];
    if (node.op != ExpressionOp::kConstant) {
      diagnostics.push_back(makeDiagnostic(layer.smoothLine, "smooth поддерживает только константы 0 или 1"));
      return false;
    }
    compiledLayer.smooth = node.constant != 0.0f;
  }

  std::vector<uint8_t> seen(compiled.expressions.size(), 0);
  for (int channel = 0; channel < 3; ++channel) {
    collectShadingNodes(compiled.expressions, compiledLayer.color.channels[channel], compiledLayer, seen);
  }
  collectShadingNodes(compiled.expressions, compiledLayer.alphaExpression, compiledLayer, seen);
  // Ascending order respects dependencies: children always precede their parents.
  std::sort(compiledLayer.xNodes.begin(), compiledLayer.xNodes.end());
  std::sort(compiledLayer.yNodes.begin(), compiledLayer.yNodes.end());
  std::sort(compiledLayer.pixelNodes.begin(), compiledLayer.pixelNodes.end());

  compiled.layers.push_back(std::move(compiledLayer));
  return true;
}

// Combines two period constraints on the same node: -1 = unconstrained so far, 0 = a
// consumer is not periodic (no reduction allowed), > 0 = the consumer repeats with that
// period. Two periods are compatible when one is an integer multiple of the other.
float combinePeriods(float a, float b) {
  if (a < 0.0f) return b;
  if (b < 0.0f) return a;
  if (a == 0.0f || b == 0.0f) return 0.0f;
  if (a == b) return a;
  const float hi = a > b ? a : b;
  const float lo = a > b ? b : a;
  const float ratio = hi / lo;
  const float rounded = std::floor(ratio + 0.5f);
  return std::fabs(ratio - rounded) < 1e-4f * rounded ? hi : 0.0f;
}

// Marks the frame-level nodes whose values cross into fixed-point shading and works out,
// for each of them, the period its per-pixel consumers are invariant under (see
// ExpressionNode::modulus). Walks the node list backwards so every consumer is final
// before its children are visited.
void annotateFixedBoundary(CompiledProgram& compiled) {
  std::vector<ExpressionNode>& nodes = compiled.expressions;
  const size_t count = nodes.size();
  std::vector<float> period(count, -1.0f);
  std::vector<uint8_t> shaded(count, 0);      // evaluated in fixed point by at least one layer
  std::vector<uint8_t> referenced(count, 0);  // read by fixed-point evaluation or colour resolution

  const auto constrain = [&](int16_t index, float value) {
    if (index < 0) return;
    referenced[static_cast<size_t>(index)] = 1;
    period[static_cast<size_t>(index)] = combinePeriods(period[static_cast<size_t>(index)], value);
  };
  const auto constantOf = [&](int16_t index, float& value) {
    if (index < 0) return false;
    const ExpressionNode& node = nodes[static_cast<size_t>(index)];
    if (node.op != ExpressionOp::kConstant) return false;
    value = node.constant;
    return true;
  };

  for (const CompiledLayer& layer : compiled.layers) {
    if (!layer.hasPerPixelShading()) continue;
    for (const std::vector<int16_t>* list : {&layer.xNodes, &layer.yNodes, &layer.pixelNodes}) {
      for (const int16_t index : *list) shaded[static_cast<size_t>(index)] = 1;
    }
    for (int channel = 0; channel < 3; ++channel) {
      const bool hue = layer.color.model == ColorModel::kHsv && channel == 0;
      constrain(layer.color.channels[channel], hue ? 360.0f : 0.0f);
    }
    constrain(layer.alphaExpression, 0.0f);
  }

  for (size_t i = count; i-- > 0;) {
    if (!shaded[i]) continue;
    const ExpressionNode& node = nodes[i];
    const float p = period[i] > 0.0f ? period[i] : 0.0f;
    const int16_t* c = node.children;
    for (int slot = 0; slot < 4; ++slot) {
      if (c[slot] >= 0) referenced[static_cast<size_t>(c[slot])] = 1;
    }
    float k = 0.0f;
    switch (node.op) {
      case ExpressionOp::kSin:
      case ExpressionOp::kCos:
        constrain(c[0], kTwoPi);
        break;
      case ExpressionOp::kFract:
      case ExpressionOp::kTri:
        constrain(c[0], 1.0f);
        break;
      case ExpressionOp::kNoise:
        constrain(c[0], kNoiseLatticePeriod);
        constrain(c[1], kNoiseLatticePeriod);
        constrain(c[2], kNoiseLatticePeriod);
        break;
      case ExpressionOp::kAdd:
      case ExpressionOp::kSubtract:
        constrain(c[0], p);
        constrain(c[1], p);
        break;
      case ExpressionOp::kNegate:
        constrain(c[0], p);
        break;
      case ExpressionOp::kMultiply:
        if (constantOf(c[1], k) && k != 0.0f) {
          constrain(c[0], p > 0.0f ? p / std::fabs(k) : 0.0f);
        } else if (constantOf(c[0], k) && k != 0.0f) {
          constrain(c[1], p > 0.0f ? p / std::fabs(k) : 0.0f);
        } else {
          constrain(c[0], 0.0f);
          constrain(c[1], 0.0f);
        }
        break;
      case ExpressionOp::kDivide:
        if (constantOf(c[1], k) && k != 0.0f) {
          constrain(c[0], p > 0.0f ? p * std::fabs(k) : 0.0f);
        } else {
          constrain(c[0], 0.0f);
          constrain(c[1], 0.0f);
        }
        break;
      case ExpressionOp::kModulo:
        // a % d is invariant under shifts of a by d while a stays non-negative.
        constrain(c[0], constantOf(c[1], k) && k > 0.0f ? k : 0.0f);
        constrain(c[1], 0.0f);
        break;
      case ExpressionOp::kFloor:
        constrain(c[0], p > 0.0f && std::floor(p) == p ? p : 0.0f);
        break;
      case ExpressionOp::kIf:
        constrain(c[0], 0.0f);
        constrain(c[1], p);
        constrain(c[2], p);
        break;
      case ExpressionOp::kDist:
        constrain(c[0], kCanvasWidth);
        constrain(c[1], 0.0f);
        constrain(c[2], kCanvasWidth);
        constrain(c[3], 0.0f);
        break;
      default:
        for (int slot = 0; slot < 4; ++slot) constrain(c[slot], 0.0f);
        break;
    }
  }

  for (size_t i = 0; i < count; ++i) {
    ExpressionNode& node = nodes[i];
    node.boundary = !node.perPixel && referenced[i] != 0;
    node.modulus = node.boundary && period[i] > 0.0f ? period[i] : 0.0f;
  }
}

bool evaluateComparison(int value, int bound, const std::string& op) {
  if (op == "<") return value < bound;
  if (op == "<=") return value <= bound;
  if (op == ">") return value > bound;
  if (op == ">=") return value >= bound;
  return false;
}

}  // namespace

bool Compiler::compile(const dsl::Program& program, CompiledProgram& compiledProgram,
                       std::vector<lamp::live::Diagnostic>& diagnostics) const {
  CompiledProgram compiled;
  compiled.effectName = program.effectName;

  std::unordered_map<std::string, size_t> spriteIndexByName;
  for (const lamp::live::dsl::SpriteDeclaration& sprite : program.sprites) {
    CompiledSprite compiledSprite;
    if (!compileSprite(sprite, program, compiledSprite, diagnostics)) {
      return false;
    }
    spriteIndexByName[sprite.name] = compiled.sprites.size();
    compiled.sprites.push_back(std::move(compiledSprite));
  }

  for (const lamp::live::dsl::TextDeclaration& text : program.texts) {
    spriteIndexByName[text.name] = compiled.sprites.size();
    compiled.sprites.push_back(compileText(text));
  }

  ExpressionCompiler expressionCompiler(compiled.expressions);

  // Clock block (D-08, D-09, D-10)
  if (program.clockBlock && program.clockBlock->hasBlock) {
    const dsl::ClockBlock& clock = *program.clockBlock;
    compiled.clockConfig.enabled = true;
    if (!clock.enabledExpression.empty()) {
      const std::string trimmedEnabled = trim(clock.enabledExpression);
      if (trimmedEnabled == "0") {
        compiled.clockConfig.enabled = false;
      } else if (trimmedEnabled != "1") {
        diagnostics.push_back(makeDiagnostic(clock.enabledLine,
            "clock.enabled поддерживает только 0 или 1 (константы)"));
        return false;
      }
    }
    if (!clock.blendMode.empty() &&
        !compileBlendMode(clock.blendMode, compiled.clockConfig.blendMode, diagnostics, clock.blendLine)) {
      return false;
    }
    if (!clock.zExpression.empty() &&
        !expressionCompiler.compile(clock.zExpression, compiled.clockConfig.zExpression, diagnostics,
                                    clock.zLine)) {
      return false;
    }
    if (!clock.alphaExpression.empty() &&
        !expressionCompiler.compile(clock.alphaExpression, compiled.clockConfig.alphaExpression,
                                    diagnostics, clock.alphaLine)) {
      return false;
    }
  }

  // Canvas block: persistence between frames.
  if (program.canvasBlock && program.canvasBlock->hasBlock && !program.canvasBlock->fadeExpression.empty()) {
    if (!expressionCompiler.compile(program.canvasBlock->fadeExpression, compiled.canvasConfig.fadeExpression,
                                    diagnostics, program.canvasBlock->fadeLine)) {
      return false;
    }
  }

  // For-loop unrolling (per D-03): the loop variable is bound as a compile-time constant.
  for (const lamp::live::dsl::ForLoopStatement& forLoop : program.forLoops) {
    int startVal = 0;
    int endVal = 0;
    int stepVal = 0;
    if (!parseIntegerLiteral(forLoop.startExpression, startVal) ||
        !parseIntegerLiteral(forLoop.endExpression, endVal) ||
        !parseIntegerLiteral(forLoop.stepExpression, stepVal)) {
      diagnostics.push_back(makeDiagnostic(forLoop.line, "Границы цикла for должны быть целыми числами"));
      return false;
    }
    if (stepVal == 0) {
      diagnostics.push_back(makeDiagnostic(forLoop.line, "Шаг цикла for не может быть нулём"));
      return false;
    }

    int iterationCount = 0;
    for (int i = startVal; evaluateComparison(i, endVal, forLoop.comparisonOperator) &&
                           iterationCount <= kMaxUnrolledLayers;
         i += stepVal) {
      ++iterationCount;
    }

    const int newLayers = iterationCount * static_cast<int>(forLoop.body.size());
    if (static_cast<int>(compiled.layers.size()) + newLayers > kMaxUnrolledLayers) {
      diagnostics.push_back(makeDiagnostic(forLoop.line,
        "Слишком много слоёв после развёртки for. Максимум: " +
        std::to_string(kMaxUnrolledLayers)));
      return false;
    }

    int iteration = 0;
    for (int i = startVal; evaluateComparison(i, endVal, forLoop.comparisonOperator) && iteration < iterationCount;
         i += stepVal, ++iteration) {
      expressionCompiler.bindLoopVariable(forLoop.loopVariable, static_cast<float>(i));
      const std::string suffix = "_" + std::to_string(i);
      for (const lamp::live::dsl::LayerDeclaration& layerTemplate : forLoop.body) {
        if (!compileLayer(layerTemplate, suffix, compiled, spriteIndexByName, expressionCompiler,
                          diagnostics)) {
          expressionCompiler.clearLoopVariable();
          return false;
        }
      }
    }
    expressionCompiler.clearLoopVariable();
  }

  for (const lamp::live::dsl::LayerDeclaration& layer : program.layers) {
    if (static_cast<int>(compiled.layers.size()) >= kMaxUnrolledLayers) {
      diagnostics.push_back(makeDiagnostic(layer.useLine,
        "Слишком много слоёв. Максимум: " + std::to_string(kMaxUnrolledLayers)));
      return false;
    }
    if (!compileLayer(layer, "", compiled, spriteIndexByName, expressionCompiler, diagnostics)) {
      return false;
    }
  }

  annotateFixedBoundary(compiled);
  compiledProgram = std::move(compiled);
  return true;
}

}  // namespace lamp::live::runtime
