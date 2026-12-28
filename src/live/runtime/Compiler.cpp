#include "live/runtime/Compiler.h"

#include <ctype.h>

#include <algorithm>
#include <cmath>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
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
// executor whether it has to be re-evaluated for every shaded pixel. The variable of `for`
// is a leaf like `t`: the body of a loop is compiled once however many times it is drawn.
class ExpressionCompiler {
 public:
  explicit ExpressionCompiler(std::vector<ExpressionNode>& nodes) : nodes_(nodes) {}

  void enterLoop(const std::string& variable) { loopVariable_ = variable; }
  void leaveLoop() { loopVariable_.clear(); }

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
    if (full_) {
      diagnostics.push_back(makeDiagnostic(sourceLine_, "Рисунок слишком сложный: в нём больше " +
                                                            std::to_string(kMaxExpressionNodes) +
                                                            " вычислений на кадр"));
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
      node.op = ExpressionOp::kLoop;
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
    uint32_t hash = (static_cast<uint32_t>(node.op) + 1U) * 2654435761U;
    for (int slot = 0; slot < 4; ++slot) {
      hash = (hash ^ static_cast<uint32_t>(static_cast<int32_t>(node.children[slot]) + 7)) * 16777619U;
    }
    if (node.op == ExpressionOp::kConstant) {
      uint32_t bits = 0;
      std::memcpy(&bits, &node.constant, sizeof(bits));
      hash = (hash ^ bits) * 16777619U;
    }
    // Slots are picked by the low bits, and round constants differ in the high ones only.
    hash = (hash ^ (hash >> 16)) * 0x85EBCA6BU;
    return hash ^ (hash >> 13);
  }

  // The slot of an identical node, or the free one where such a node belongs.
  size_t slotOf(const ExpressionNode& node) const {
    size_t slot = hashNode(node) & (slots_.size() - 1);
    while (slots_[slot] >= 0 && !sameNode(nodes_[static_cast<size_t>(slots_[slot])], node)) {
      slot = (slot + 1) & (slots_.size() - 1);
    }
    return slot;
  }

  // Returns the index of an identical node or -1.
  int16_t findExisting(const ExpressionNode& node) const {
    return slots_.empty() ? -1 : slots_[slotOf(node)];
  }

  int16_t pushNode(const ExpressionNode& node) {
    if (nodes_.size() >= kMaxExpressionNodes) {
      full_ = true;  // compile() refuses the program
      return 0;
    }
    nodes_.push_back(node);
    // At most half of the slots are taken, so the way to a free one stays short.
    if (nodes_.size() * 2 > slots_.size()) {
      slots_.assign(slots_.empty() ? 128 : slots_.size() * 2, -1);
      for (size_t index = 0; index < nodes_.size(); ++index) remember(index);
    } else {
      remember(nodes_.size() - 1);
    }
    return static_cast<int16_t>(nodes_.size() - 1);
  }

  // Every random() is a dice of its own: it is never found again.
  void remember(size_t index) {
    if (!isRandomOp(nodes_[index].op)) slots_[slotOf(nodes_[index])] = static_cast<int16_t>(index);
  }

  // Appends a node: computes dependency flags, folds constant sub-trees and reuses an
  // identical pure sub-tree when one already exists (common subexpression elimination).
  int16_t appendNode(ExpressionNode node) {
    uint8_t deps = leafDependencies(node.op);
    if (isRandomOp(node.op) && !loopVariable_.empty()) deps |= kDepLoop;  // a dice on every pass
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
    node.perPixel = (deps & kDepPixel) != 0;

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
  // Where to look for a node that is already there: indices of nodes, two bytes each. A hash
  // map would take a heap block per node, more than the node itself.
  std::vector<int16_t> slots_;
  bool full_ = false;
  std::string input_;
  size_t position_ = 0;
  int depth_ = 0;
  uint32_t sourceLine_ = 0;
  std::string loopVariable_;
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

// Gives a sprite its cells out of the `room` all sprites of the program share.
bool takeCells(CompiledSprite& sprite, size_t width, size_t height, size_t frames, size_t& room,
               std::vector<lamp::live::Diagnostic>& diagnostics) {
  if (width > room || height > room || width * height > room || width * height * frames > room) {
    diagnostics.push_back(makeDiagnostic(0, "Спрайты и надписи не помещаются в память: вместе больше " +
                                                std::to_string(kMaxSpriteCells) + " точек"));
    return false;
  }
  room -= width * height * frames;
  sprite.width = static_cast<int16_t>(width);
  sprite.height = static_cast<int16_t>(height);
  sprite.frameCount = static_cast<int16_t>(frames);
  sprite.cells.assign(width * height * frames, kEmptyCell);
  return true;
}

// Lays the pictures of a sprite into its cells, all as large as the largest of them. `codes`
// says what byte each character becomes.
bool drawBitmaps(const std::vector<const std::string*>& bitmaps, const uint8_t (&codes)[256], size_t& room,
                 CompiledSprite& sprite, std::vector<lamp::live::Diagnostic>& diagnostics) {
  size_t width = 0;
  size_t height = 0;
  for (const std::string* bitmap : bitmaps) {
    size_t rows = 1;
    size_t column = 0;
    for (const char ch : *bitmap) {
      column = ch == '\n' ? 0 : column + 1;
      if (ch == '\n') ++rows;
      width = std::max(width, column);
    }
    height = std::max(height, rows);
  }
  if (!takeCells(sprite, width, height, bitmaps.size(), room, diagnostics)) return false;

  uint8_t* frame = sprite.cells.data();
  for (const std::string* bitmap : bitmaps) {
    uint8_t* row = frame;
    size_t column = 0;
    for (const char ch : *bitmap) {
      if (ch == '\n') {
        row += width;
        column = 0;
      } else {
        row[column++] = codes[static_cast<uint8_t>(ch)];
      }
    }
    frame += width * height;
  }
  return true;
}

bool compileSprite(const lamp::live::dsl::SpriteDeclaration& sprite,
                   const lamp::live::dsl::Program& program, size_t& room, CompiledSprite& compiledSprite,
                   std::vector<lamp::live::Diagnostic>& diagnostics) {
  compiledSprite.name = sprite.name;

  // A character is a cell of the layer's colour unless the palette knows it.
  uint8_t codes[256];
  std::fill(std::begin(codes), std::end(codes), static_cast<uint8_t>(kLayerColorCell));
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
    for (const auto& entry : palette->entries) {
      lamp::Rgb rgb{255, 255, 255};
      if (!evaluateStaticColor(entry.colorExpression, rgb, diagnostics, 0)) {
        return false;
      }
      uint8_t& code = codes[static_cast<uint8_t>(entry.key)];
      if (code < kFirstPaletteCell) {
        if (compiledSprite.palette.size() > UINT8_MAX - kFirstPaletteCell) {
          diagnostics.push_back(makeDiagnostic(0, "Слишком много цветов в палитре " + sprite.paletteName));
          return false;
        }
        code = static_cast<uint8_t>(kFirstPaletteCell + compiledSprite.palette.size());
        compiledSprite.palette.push_back(rgb);
      } else {
        compiledSprite.palette[static_cast<size_t>(code - kFirstPaletteCell)] = rgb;
      }
    }
  }
  for (const char blank : {'.', ' ', '\t', '\r'}) codes[static_cast<uint8_t>(blank)] = kEmptyCell;

  std::vector<const std::string*> bitmaps;
  for (const lamp::live::dsl::SpriteFrameDeclaration& frame : sprite.frames) bitmaps.push_back(&frame.bitmap);
  if (bitmaps.empty()) bitmaps.push_back(&sprite.bitmap);
  return drawBitmaps(bitmaps, codes, room, compiledSprite, diagnostics);
}

bool compileText(const lamp::live::dsl::TextDeclaration& text, size_t& room, CompiledSprite& compiledSprite,
                 std::vector<lamp::live::Diagnostic>& diagnostics) {
  compiledSprite.name = text.name;

  std::vector<const FontGlyph*> glyphs;
  for (size_t pos = 0; pos < text.content.size();) {
    glyphs.push_back(getFontGlyph(decodeUtf8Char(text.content, pos)));  // nullptr leaves a gap
  }

  constexpr size_t kAdvance = kFontGlyphWidth + kFontCharSpacing;
  const size_t width = glyphs.empty() ? 0 : glyphs.size() * kAdvance - static_cast<size_t>(kFontCharSpacing);
  if (!takeCells(compiledSprite, width, kFontGlyphHeight, 1, room, diagnostics)) return false;
  for (size_t index = 0; index < glyphs.size(); ++index) {
    if (glyphs[index] == nullptr) continue;
    for (int row = 0; row < kFontGlyphHeight; ++row) {
      uint8_t* cell = &compiledSprite.cells[static_cast<size_t>(row) * width + index * kAdvance];
      for (int column = 0; column < kFontGlyphWidth; ++column, ++cell) {
        if (glyphs[index]->rows[row] & (1 << (kFontGlyphWidth - 1 - column))) *cell = kLayerColorCell;
      }
    }
  }
  return true;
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
    if ((node.deps & kDepPixel) == kDepX) {
      layer.xNodes.push_back(index);
    } else if ((node.deps & kDepPixel) == kDepY) {
      layer.yNodes.push_back(index);
    } else {
      layer.pixelNodes.push_back(index);
    }
    for (int slot = 0; slot < 4; ++slot) {
      if (node.children[slot] >= 0) stack.push_back(node.children[slot]);
    }
  }
}

// Adds to `list` the nodes under `root` that change from pass to pass of a loop. Under a
// colour or an opacity (`shaded`) the per-pixel nodes are left out: they are evaluated later,
// pixel by pixel, and only what they read is needed in advance.
void collectPassNodes(const std::vector<ExpressionNode>& nodes, int16_t root, bool shaded,
                      std::vector<uint8_t>& seen, std::vector<int16_t>& list) {
  std::vector<int16_t> stack(1, root);
  while (!stack.empty()) {
    const int16_t index = stack.back();
    stack.pop_back();
    if (index < 0 || seen[static_cast<size_t>(index)]) continue;
    const ExpressionNode& node = nodes[static_cast<size_t>(index)];
    if ((node.deps & kDepLoop) == 0) continue;
    seen[static_cast<size_t>(index)] = 1;
    if (!shaded || !node.perPixel) list.push_back(index);
    stack.insert(stack.end(), std::begin(node.children), std::end(node.children));
  }
}

// The passes of a `for`; a layer outside of loops has one.
struct LoopPasses {
  int32_t start = 0;
  int32_t step = 0;
  int16_t count = 1;
};

bool compileExpressionOrDefault(ExpressionCompiler& compiler, const std::string& expression,
                                const char* fallback, int16_t& target,
                                std::vector<lamp::live::Diagnostic>& diagnostics, uint32_t line) {
  return compiler.compile(expression.empty() ? fallback : expression, target, diagnostics, line);
}

bool compileLayer(const lamp::live::dsl::LayerDeclaration& layer, const LoopPasses& passes,
                  CompiledProgram& compiled,
                  const std::unordered_map<std::string, size_t>& spriteIndexByName,
                  ExpressionCompiler& compiler, std::vector<lamp::live::Diagnostic>& diagnostics) {
  CompiledLayer compiledLayer;
  compiledLayer.name = layer.name;
  compiledLayer.passes = passes.count;
  compiledLayer.loopStart = passes.start;
  compiledLayer.loopStep = passes.step;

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
    if (!compiler.compile(layer.smoothExpression, compiledLayer.smoothExpression, diagnostics, layer.smoothLine)) {
      return false;
    }
    const ExpressionNode& node = compiled.expressions[static_cast<size_t>(compiledLayer.smoothExpression)];
    if (node.op != ExpressionOp::kConstant && node.deps != kDepLoop) {
      diagnostics.push_back(makeDiagnostic(layer.smoothLine, "smooth поддерживает только константы 0 или 1"));
      return false;
    }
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

  seen.assign(seen.size(), 0);
  for (const int16_t root : {compiledLayer.visibleExpression, compiledLayer.zExpression}) {
    collectPassNodes(compiled.expressions, root, false, seen, compiledLayer.orderNodes);
  }
  std::sort(compiledLayer.orderNodes.begin(), compiledLayer.orderNodes.end());

  // Position first: there a per-pixel node counts as a plain number, and must be on the list.
  seen.assign(seen.size(), 0);
  for (const int16_t root : {compiledLayer.xExpression, compiledLayer.yExpression, compiledLayer.scaleExpression,
                             compiledLayer.rotationExpression, compiledLayer.frameExpression,
                             compiledLayer.smoothExpression}) {
    collectPassNodes(compiled.expressions, root, false, seen, compiledLayer.passNodes);
  }
  for (const int16_t root : {compiledLayer.color.channels[0], compiledLayer.color.channels[1],
                             compiledLayer.color.channels[2], compiledLayer.alphaExpression}) {
    collectPassNodes(compiled.expressions, root, true, seen, compiledLayer.passNodes);
  }
  std::sort(compiledLayer.passNodes.begin(), compiledLayer.passNodes.end());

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
        constrain(c[0], kCanvasPeriod);
        constrain(c[1], 0.0f);
        constrain(c[2], kCanvasPeriod);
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
  size_t room = kMaxSpriteCells;
  for (const lamp::live::dsl::SpriteDeclaration& sprite : program.sprites) {
    CompiledSprite compiledSprite;
    if (!compileSprite(sprite, program, room, compiledSprite, diagnostics)) {
      return false;
    }
    spriteIndexByName[sprite.name] = compiled.sprites.size();
    compiled.sprites.push_back(std::move(compiledSprite));
  }

  for (const lamp::live::dsl::TextDeclaration& text : program.texts) {
    CompiledSprite compiledSprite;
    if (!compileText(text, room, compiledSprite, diagnostics)) {
      return false;
    }
    spriteIndexByName[text.name] = compiled.sprites.size();
    compiled.sprites.push_back(std::move(compiledSprite));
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

  int drawnLayers = 0;
  size_t compiledPlain = 0;
  const auto compilePlainLayers = [&](size_t end) {
    for (; compiledPlain < end; ++compiledPlain) {
      const lamp::live::dsl::LayerDeclaration& layer = program.layers[compiledPlain];
      if (++drawnLayers > kMaxDrawnLayers) {
        diagnostics.push_back(makeDiagnostic(layer.useLine,
          "Слишком много слоёв. Максимум: " + std::to_string(kMaxDrawnLayers)));
        return false;
      }
      if (!compileLayer(layer, LoopPasses{}, compiled, spriteIndexByName, expressionCompiler, diagnostics)) {
        return false;
      }
    }
    return true;
  };

  // The body of a loop is compiled once and drawn as many times as the loop goes round. What is
  // written later is drawn over what is written before, be it a layer or a loop.
  for (const lamp::live::dsl::ForLoopStatement& forLoop : program.forLoops) {
    if (!compilePlainLayers(forLoop.layersBefore)) return false;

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

    LoopPasses passes;
    passes.start = startVal;
    passes.step = stepVal;
    passes.count = 0;
    while (passes.count <= kMaxDrawnLayers &&
           evaluateComparison(startVal + passes.count * stepVal, endVal, forLoop.comparisonOperator)) {
      ++passes.count;
    }
    if (passes.count == 0) continue;

    drawnLayers += passes.count * static_cast<int>(forLoop.body.size());
    if (drawnLayers > kMaxDrawnLayers) {
      diagnostics.push_back(makeDiagnostic(forLoop.line,
        "Слишком много слоёв после развёртки for. Максимум: " +
        std::to_string(kMaxDrawnLayers)));
      return false;
    }

    const size_t first = compiled.layers.size();
    expressionCompiler.enterLoop(forLoop.loopVariable);
    for (const lamp::live::dsl::LayerDeclaration& layer : forLoop.body) {
      if (!compileLayer(layer, passes, compiled, spriteIndexByName, expressionCompiler, diagnostics)) {
        return false;
      }
    }
    expressionCompiler.leaveLoop();
    if (first < compiled.layers.size()) {
      compiled.layers[first].loopLayers = static_cast<uint16_t>(compiled.layers.size() - first);
    }
  }
  if (!compilePlainLayers(program.layers.size())) return false;

  // What is left of the growth would stay taken for as long as the picture is on the lamp.
  compiled.expressions.shrink_to_fit();
  compiled.layers.shrink_to_fit();
  annotateFixedBoundary(compiled);
  compiledProgram = std::move(compiled);
  return true;
}

}  // namespace lamp::live::runtime
