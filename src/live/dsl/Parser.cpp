#include "live/dsl/Parser.h"

#include <unordered_set>
#include <utility>
#include <vector>

#include "live/dsl/Lexer.h"

namespace lamp::live::dsl {

namespace {

lamp::live::Diagnostic makeDiagnostic(uint32_t line, uint32_t column,
                                      const std::string& message) {
  lamp::live::Diagnostic diagnostic;
  diagnostic.line = line;
  diagnostic.column = column;
  diagnostic.message = message;
  return diagnostic;
}

class ParserState {
 public:
  explicit ParserState(const std::string& source) : lexer_(source) { readStatement(); }

  const Token& current() const { return tokens_[index_]; }

  bool match(TokenType type) {
    if (current().type != type) {
      return false;
    }
    if (++index_ == tokens_.size()) readStatement();
    return true;
  }

  // Why the text could not be read to the end; empty while it can.
  const std::vector<lamp::live::Diagnostic>& fault() const { return fault_; }

  bool expect(TokenType type, const std::string& message,
              std::vector<lamp::live::Diagnostic>& diagnostics) {
    if (match(type)) {
      return true;
    }

    diagnostics.push_back(makeDiagnostic(current().line, current().column, message));
    return false;
  }

 private:
  void readStatement() {
    index_ = 0;
    if (fault_.empty() && lexer_.next(tokens_, fault_)) return;
    tokens_.assign(1, Token{});
    tokens_[0].type = TokenType::kEof;
  }

  Lexer lexer_;
  std::vector<Token> tokens_;  // of one statement, never empty
  size_t index_ = 0;
  std::vector<lamp::live::Diagnostic> fault_;
};

void skipNewlines(ParserState& state) {
  while (state.match(TokenType::kNewline)) {
  }
}

bool parseSprite(ParserState& state, Program& program,
                 std::vector<lamp::live::Diagnostic>& diagnostics) {
  Token nameToken = state.current();
  if (!state.expect(TokenType::kIdentifier, "Ожидалось имя sprite", diagnostics)) {
    return false;
  }

  SpriteDeclaration sprite;
  sprite.name = nameToken.text;

  // Optional palette reference: sprite name palette palname {
  if (state.current().type == TokenType::kKeywordPalette) {
    state.match(TokenType::kKeywordPalette);
    Token palToken = state.current();
    if (!state.expect(TokenType::kIdentifier, "Ожидалось имя палитры после palette", diagnostics)) {
      return false;
    }
    sprite.paletteName = palToken.text;
  }

  if (!state.expect(TokenType::kLeftBrace, "Ожидался символ { после sprite", diagnostics)) {
    return false;
  }

  skipNewlines(state);

  // Detect sprite style: single-bitmap (kKeywordBitmap) or multi-frame (kKeywordFrame)
  if (state.current().type == TokenType::kKeywordFrame) {
    while (state.current().type == TokenType::kKeywordFrame) {
      state.match(TokenType::kKeywordFrame);
      Token frameName = state.current();
      if (!state.expect(TokenType::kIdentifier, "Ожидалось имя кадра", diagnostics)) {
        return false;
      }
      if (!state.expect(TokenType::kLeftBrace, "Ожидался символ { после имени кадра", diagnostics)) {
        return false;
      }
      skipNewlines(state);
      if (!state.expect(TokenType::kKeywordBitmap, "Ожидалось свойство bitmap в кадре", diagnostics)) {
        return false;
      }
      Token bitmapToken = state.current();
      if (!state.expect(TokenType::kMultilineString, "Ожидался bitmap блок кадра", diagnostics)) {
        return false;
      }
      skipNewlines(state);
      if (!state.expect(TokenType::kRightBrace, "Ожидался символ } после кадра", diagnostics)) {
        return false;
      }
      SpriteFrameDeclaration frame;
      frame.name = frameName.text;
      frame.bitmap = bitmapToken.text;
      sprite.frames.push_back(frame);
      skipNewlines(state);
    }
  } else {
    if (!state.expect(TokenType::kKeywordBitmap, "Ожидалось свойство bitmap", diagnostics)) {
      return false;
    }
    Token bitmapToken = state.current();
    if (!state.expect(TokenType::kMultilineString, "Ожидался bitmap блок", diagnostics)) {
      return false;
    }
    sprite.bitmap = bitmapToken.text;
    skipNewlines(state);
  }

  if (!state.expect(TokenType::kRightBrace, "Ожидался символ } после sprite", diagnostics)) {
    return false;
  }

  program.sprites.push_back(sprite);
  skipNewlines(state);
  return true;
}

bool parseText(ParserState& state, Program& program,
               std::vector<lamp::live::Diagnostic>& diagnostics) {
  Token nameToken = state.current();
  if (!state.expect(TokenType::kIdentifier, "Ожидалось имя text", diagnostics)) {
    return false;
  }

  Token contentToken = state.current();
  if (!state.expect(TokenType::kString, "Ожидалась строка text", diagnostics)) {
    return false;
  }

  TextDeclaration text;
  text.name = nameToken.text;
  text.content = contentToken.text;
  program.texts.push_back(text);
  skipNewlines(state);
  return true;
}

// Parses `name { ...properties... }` after the `layer` keyword. Shared by top-level
// layers and for-loop bodies so both accept exactly the same property set.
bool parseLayerDeclaration(ParserState& state, LayerDeclaration& layer,
                           std::vector<lamp::live::Diagnostic>& diagnostics) {
  Token nameToken = state.current();
  if (!state.expect(TokenType::kIdentifier, "Ожидалось имя layer", diagnostics) ||
      !state.expect(TokenType::kLeftBrace, "Ожидался символ { после layer", diagnostics)) {
    return false;
  }

  layer.name = nameToken.text;
  skipNewlines(state);

  while (state.current().type != TokenType::kRightBrace && state.current().type != TokenType::kEof) {
    const Token propertyToken = state.current();
    switch (propertyToken.type) {
      case TokenType::kKeywordUse: {
        state.match(TokenType::kKeywordUse);
        Token valueToken = state.current();
        if (!state.expect(TokenType::kIdentifier, "Ожидалось имя sprite после use", diagnostics)) {
          return false;
        }
        layer.spriteName = valueToken.text;
        layer.useLine = valueToken.line;
        break;
      }
      case TokenType::kKeywordColor: {
        state.match(TokenType::kKeywordColor);
        Token valueToken = state.current();
        if (!state.expect(TokenType::kExpression, "Ожидалось выражение color", diagnostics)) {
          return false;
        }
        layer.colorExpression = valueToken.text;
        layer.colorLine = valueToken.line;
        break;
      }
      case TokenType::kKeywordX:
      case TokenType::kKeywordY:
      case TokenType::kKeywordScale:
      case TokenType::kKeywordRotation:
      case TokenType::kKeywordBlend:
      case TokenType::kKeywordVisible:
      case TokenType::kKeywordFrame:
      case TokenType::kKeywordZ:
      case TokenType::kIdentifier: {
        if (propertyToken.type == TokenType::kIdentifier && propertyToken.text != "alpha" &&
            propertyToken.text != "smooth") {
          diagnostics.push_back(makeDiagnostic(propertyToken.line, propertyToken.column,
                                               "Свойство слоя не поддерживается в v1: " +
                                                   propertyToken.text));
          return false;
        }
        state.match(propertyToken.type);
        if (!state.expect(TokenType::kEquals, "Ожидался символ =", diagnostics)) {
          return false;
        }
        Token valueToken = state.current();
        if (!state.expect(TokenType::kExpression, "Ожидалось выражение свойства", diagnostics)) {
          return false;
        }

        switch (propertyToken.type) {
          case TokenType::kKeywordX:
            layer.xExpression = valueToken.text;
            layer.xLine = valueToken.line;
            break;
          case TokenType::kKeywordY:
            layer.yExpression = valueToken.text;
            layer.yLine = valueToken.line;
            break;
          case TokenType::kKeywordScale:
            layer.scaleExpression = valueToken.text;
            layer.scaleLine = valueToken.line;
            break;
          case TokenType::kKeywordRotation:
            layer.rotationExpression = valueToken.text;
            layer.rotationLine = valueToken.line;
            break;
          case TokenType::kKeywordBlend:
            layer.blendMode = valueToken.text;
            layer.blendLine = valueToken.line;
            break;
          case TokenType::kKeywordFrame:
            layer.frameExpression = valueToken.text;
            layer.frameLine = valueToken.line;
            break;
          case TokenType::kKeywordZ:
            layer.zExpression = valueToken.text;
            layer.zLine = valueToken.line;
            break;
          case TokenType::kKeywordVisible:
            layer.visibleExpression = valueToken.text;
            layer.visibleLine = valueToken.line;
            break;
          default:
            if (propertyToken.text == "alpha") {
              layer.alphaExpression = valueToken.text;
              layer.alphaLine = valueToken.line;
            } else {
              layer.smoothExpression = valueToken.text;
              layer.smoothLine = valueToken.line;
            }
            break;
        }
        break;
      }
      case TokenType::kUnknown:
        diagnostics.push_back(makeDiagnostic(propertyToken.line, propertyToken.column,
                                             "Свойство слоя не поддерживается в v1: " +
                                                 propertyToken.text));
        return false;
      default:
        diagnostics.push_back(makeDiagnostic(propertyToken.line, propertyToken.column,
                                             "Неожиданный токен в layer"));
        return false;
    }

    skipNewlines(state);
  }

  if (!state.expect(TokenType::kRightBrace, "Ожидался символ } после layer", diagnostics)) {
    return false;
  }

  skipNewlines(state);
  return true;
}

bool parseLayer(ParserState& state, Program& program,
                std::vector<lamp::live::Diagnostic>& diagnostics) {
  LayerDeclaration layer;
  if (!parseLayerDeclaration(state, layer, diagnostics)) {
    return false;
  }
  program.layers.push_back(layer);
  return true;
}

void skipToNextTopLevel(ParserState& state) {
  while (state.current().type != TokenType::kEof &&
         state.current().type != TokenType::kKeywordSprite &&
         state.current().type != TokenType::kKeywordText &&
         state.current().type != TokenType::kKeywordLayer &&
         state.current().type != TokenType::kKeywordFor) {
    state.match(state.current().type);
  }
}

bool isIntegerLiteral(const std::string& s) {
  if (s.empty()) return false;
  size_t start = (s[0] == '-') ? 1 : 0;
  if (start >= s.length()) return false;
  for (size_t i = start; i < s.length(); ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
  }
  return true;
}

bool parseForLoop(ParserState& state, Program& program, uint32_t forLine,
                  std::vector<lamp::live::Diagnostic>& diagnostics) {
  // for keyword already consumed by caller (parseProgram)

  Token loopVar = state.current();
  if (!state.expect(TokenType::kIdentifier, "Ожидалось имя переменной цикла", diagnostics)) {
    return false;
  }

  static const std::unordered_set<std::string> kReservedWords = {
    "t", "dt", "temp", "humidity",
    "x", "y", "nx", "ny", "w", "h", "pi",
    "sin", "cos", "abs", "min", "max", "clamp", "mix", "lerp", "smoothstep",
    "floor", "fract", "sqrt", "pow", "step", "tri", "ease", "noise", "dist", "fmod",
    "random", "randf", "if",
    "rgb", "hsv"
  };
  if (kReservedWords.count(loopVar.text)) {
    diagnostics.push_back(makeDiagnostic(loopVar.line, loopVar.column,
      "Имя переменной цикла не может совпадать со встроенным: " + loopVar.text));
    skipToNextTopLevel(state);
    return false;
  }

  if (!state.expect(TokenType::kEquals, "Ожидался символ =", diagnostics)) {
    return false;
  }
  Token startExpr = state.current();
  if (!state.expect(TokenType::kExpression, "Ожидалось начальное значение цикла", diagnostics)) {
    return false;
  }

  state.match(TokenType::kSemicolon);

  Token condVar = state.current();
  if (!state.expect(TokenType::kIdentifier, "Ожидалось имя переменной цикла", diagnostics)) {
    return false;
  }
  if (condVar.text != loopVar.text) {
    diagnostics.push_back(makeDiagnostic(condVar.line, condVar.column,
      "Имя переменной цикла должно совпадать: " + loopVar.text));
    return false;
  }

  std::string compOp = state.current().text;
  if (state.current().type == TokenType::kUnknown &&
      (compOp == "<" || compOp == "<=" || compOp == ">" || compOp == ">=")) {
    state.match(TokenType::kUnknown);
  } else {
    diagnostics.push_back(makeDiagnostic(state.current().line, state.current().column,
      "Ожидался оператор сравнения (<, <=, >, >=)"));
    return false;
  }

  Token endExpr = state.current();
  if (!state.expect(TokenType::kExpression, "Ожидалось конечное значение цикла", diagnostics)) {
    return false;
  }

  state.match(TokenType::kSemicolon);

  Token stepVar = state.current();
  if (!state.expect(TokenType::kIdentifier, "Ожидалось имя переменной цикла", diagnostics)) {
    return false;
  }
  if (stepVar.text != loopVar.text) {
    diagnostics.push_back(makeDiagnostic(stepVar.line, stepVar.column,
      "Имя переменной цикла должно совпадать: " + loopVar.text));
    return false;
  }
  if (!state.expect(TokenType::kEquals, "Ожидался символ =", diagnostics)) {
    return false;
  }

  // Step: `N`, `k + N` or `k - N`.
  bool negativeStep = false;
  if (state.current().type == TokenType::kIdentifier && state.current().text == loopVar.text) {
    state.match(TokenType::kIdentifier);
    const std::string sign = state.current().text;
    if (state.current().type != TokenType::kUnknown || (sign != "+" && sign != "-")) {
      diagnostics.push_back(makeDiagnostic(state.current().line, state.current().column,
        "Шаг цикла должен быть вида k = k + N или k = k - N"));
      return false;
    }
    negativeStep = sign == "-";
    state.match(TokenType::kUnknown);
  }
  Token stepExpr = state.current();
  if (!state.expect(TokenType::kExpression, "Ожидался шаг цикла", diagnostics)) {
    return false;
  }

  if (!isIntegerLiteral(startExpr.text) || !isIntegerLiteral(endExpr.text) ||
      !isIntegerLiteral(stepExpr.text)) {
    diagnostics.push_back(makeDiagnostic(startExpr.line, startExpr.column,
      "Границы цикла for должны быть целыми числами"));
    return false;
  }

  skipNewlines(state);
  if (!state.expect(TokenType::kLeftBrace, "Ожидался символ { после заголовка for", diagnostics)) {
    return false;
  }

  ForLoopStatement forLoop;
  forLoop.loopVariable = loopVar.text;
  forLoop.startExpression = startExpr.text;
  forLoop.endExpression = endExpr.text;
  forLoop.stepExpression = negativeStep ? "-" + stepExpr.text : stepExpr.text;
  forLoop.comparisonOperator = compOp;
  forLoop.line = forLine;
  forLoop.layersBefore = program.layers.size();

  skipNewlines(state);
  while (state.current().type == TokenType::kKeywordLayer) {
    state.match(TokenType::kKeywordLayer);
    LayerDeclaration bodyLayer;
    if (!parseLayerDeclaration(state, bodyLayer, diagnostics)) {
      return false;
    }
    forLoop.body.push_back(bodyLayer);
  }

  if (!state.expect(TokenType::kRightBrace, "Ожидался символ } после тела for (внутри for допустимы только layer)",
                    diagnostics)) {
    return false;
  }

  program.forLoops.push_back(forLoop);
  skipNewlines(state);
  return true;
}

bool parsePalette(ParserState& state, Program& program,
                  std::vector<lamp::live::Diagnostic>& diagnostics) {
  Token nameToken = state.current();
  if (!state.expect(TokenType::kIdentifier, "Ожидалось имя палитры", diagnostics) ||
      !state.expect(TokenType::kLeftBrace, "Ожидался символ { после имени палитры", diagnostics)) {
    return false;
  }

  PaletteDeclaration palette;
  palette.name = nameToken.text;
  skipNewlines(state);

  while (state.current().type != TokenType::kRightBrace && state.current().type != TokenType::kEof) {
    Token keyToken = state.current();
    if (!state.expect(TokenType::kIdentifier, "Ожидался символ палитры", diagnostics)) {
      return false;
    }
    if (keyToken.text.length() != 1) {
      diagnostics.push_back(makeDiagnostic(keyToken.line, keyToken.column,
        "Ключ палитры должен быть одним символом: " + keyToken.text));
      return false;
    }

    if (!state.expect(TokenType::kEquals, "Ожидался символ =", diagnostics)) {
      return false;
    }

    Token colorToken = state.current();
    if (!state.expect(TokenType::kExpression, "Ожидалось выражение цвета", diagnostics)) {
      return false;
    }

    PaletteEntry entry;
    entry.key = keyToken.text[0];
    entry.colorExpression = colorToken.text;
    palette.entries.push_back(entry);

    skipNewlines(state);
  }

  if (!state.expect(TokenType::kRightBrace, "Ожидался символ } после палитры", diagnostics)) {
    return false;
  }

  program.palettes.push_back(palette);
  skipNewlines(state);
  return true;
}

// Reads `<prop> = <expr>` entries until the closing brace. Supported props are matched by name.
bool parseNamedProperty(ParserState& state, std::string& expression, uint32_t& line,
                        const char* what, std::vector<lamp::live::Diagnostic>& diagnostics) {
  state.match(state.current().type);
  if (!state.expect(TokenType::kEquals, std::string("Ожидался знак = после ") + what, diagnostics)) {
    return false;
  }
  Token value = state.current();
  if (!state.expect(TokenType::kExpression, std::string("Ожидалось выражение для ") + what, diagnostics)) {
    return false;
  }
  expression = value.text;
  line = value.line;
  return true;
}

bool parseClockBlock(ParserState& state, Program& program,
                     std::vector<lamp::live::Diagnostic>& diagnostics) {
  ClockBlock& clock = *program.clockBlock;
  clock.hasBlock = true;
  if (!state.expect(TokenType::kLeftBrace, "Ожидался символ { после clock", diagnostics)) return false;
  skipNewlines(state);
  while (state.current().type != TokenType::kRightBrace && state.current().type != TokenType::kEof) {
    const Token prop = state.current();
    bool ok = false;
    if (prop.type == TokenType::kIdentifier && prop.text == "enabled") {
      ok = parseNamedProperty(state, clock.enabledExpression, clock.enabledLine, "enabled", diagnostics);
    } else if (prop.type == TokenType::kKeywordZ) {
      ok = parseNamedProperty(state, clock.zExpression, clock.zLine, "z", diagnostics);
    } else if (prop.type == TokenType::kKeywordBlend) {
      ok = parseNamedProperty(state, clock.blendMode, clock.blendLine, "blend", diagnostics);
    } else if (prop.type == TokenType::kIdentifier && prop.text == "alpha") {
      ok = parseNamedProperty(state, clock.alphaExpression, clock.alphaLine, "alpha", diagnostics);
    } else {
      diagnostics.push_back(makeDiagnostic(prop.line, prop.column,
          "Неизвестное свойство в блоке clock: " + prop.text));
      return false;
    }
    if (!ok) return false;
    skipNewlines(state);
  }
  if (!state.expect(TokenType::kRightBrace, "Ожидался символ } после блока clock", diagnostics)) return false;
  skipNewlines(state);
  return true;
}

bool parseCanvasBlock(ParserState& state, Program& program,
                      std::vector<lamp::live::Diagnostic>& diagnostics) {
  CanvasBlock& canvas = *program.canvasBlock;
  canvas.hasBlock = true;
  if (!state.expect(TokenType::kLeftBrace, "Ожидался символ { после canvas", diagnostics)) return false;
  skipNewlines(state);
  while (state.current().type != TokenType::kRightBrace && state.current().type != TokenType::kEof) {
    const Token prop = state.current();
    if (prop.type == TokenType::kIdentifier && prop.text == "fade") {
      if (!parseNamedProperty(state, canvas.fadeExpression, canvas.fadeLine, "fade", diagnostics)) {
        return false;
      }
    } else {
      diagnostics.push_back(makeDiagnostic(prop.line, prop.column,
          "Неизвестное свойство в блоке canvas: " + prop.text + " (поддерживается fade)"));
      return false;
    }
    skipNewlines(state);
  }
  if (!state.expect(TokenType::kRightBrace, "Ожидался символ } после блока canvas", diagnostics)) return false;
  skipNewlines(state);
  return true;
}

bool parseStatements(ParserState& state, Program& program,
                     std::vector<lamp::live::Diagnostic>& diagnostics) {
  skipNewlines(state);

  if (state.current().type != TokenType::kKeywordEffect) {
    diagnostics.push_back(makeDiagnostic(state.current().line, state.current().column,
                                         "Ожидалось объявление effect"));
    return false;
  }

  state.match(TokenType::kKeywordEffect);
  Token effectNameToken = state.current();
  if (!state.expect(TokenType::kString, "Ожидалось имя effect", diagnostics)) {
    return false;
  }

  Program parsedProgram;
  parsedProgram.effectName = effectNameToken.text;
  skipNewlines(state);

  while (state.current().type != TokenType::kEof) {
    const Token head = state.current();
    switch (head.type) {
      case TokenType::kKeywordClock:
        state.match(head.type);
        if (!parseClockBlock(state, parsedProgram, diagnostics)) return false;
        break;
      case TokenType::kKeywordCanvas:
        state.match(head.type);
        if (!parseCanvasBlock(state, parsedProgram, diagnostics)) return false;
        break;
      case TokenType::kKeywordPalette:
        state.match(head.type);
        if (!parsePalette(state, parsedProgram, diagnostics)) return false;
        break;
      case TokenType::kKeywordSprite:
        state.match(head.type);
        if (!parseSprite(state, parsedProgram, diagnostics)) return false;
        break;
      case TokenType::kKeywordText:
        state.match(head.type);
        if (!parseText(state, parsedProgram, diagnostics)) return false;
        break;
      case TokenType::kKeywordLayer:
        state.match(head.type);
        if (!parseLayer(state, parsedProgram, diagnostics)) return false;
        break;
      case TokenType::kKeywordFor:
        state.match(head.type);
        if (!parseForLoop(state, parsedProgram, head.line, diagnostics)) return false;
        break;
      case TokenType::kNewline:
        skipNewlines(state);
        break;
      case TokenType::kUnknown:
        diagnostics.push_back(makeDiagnostic(head.line, head.column,
                                             "Неожиданная конструкция DSL: " + head.text));
        return false;
      default:
        diagnostics.push_back(makeDiagnostic(head.line, head.column,
                                             "Ожидалось объявление palette, sprite, text, layer, for, clock или canvas"));
        return false;
    }
  }

  program = std::move(parsedProgram);
  return true;
}

}  // namespace

bool parseProgram(const std::string& source, Program& program,
                  std::vector<lamp::live::Diagnostic>& diagnostics) {
  ParserState state(source);
  const size_t told = diagnostics.size();
  const bool parsed = parseStatements(state, program, diagnostics);
  if (state.fault().empty()) return parsed;

  // To the parser the text ended where it could not be read: what it said then is no news.
  diagnostics.resize(told);
  diagnostics.insert(diagnostics.end(), state.fault().begin(), state.fault().end());
  return false;
}

}  // namespace lamp::live::dsl
