#include "live/dsl/Lexer.h"

#include <utility>
#include <vector>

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

std::string trim(const std::string& text) {
  const std::string whitespace = " \t\r";
  const std::string::size_type start = text.find_first_not_of(whitespace);
  if (start == std::string::npos) {
    return "";
  }

  const std::string::size_type end = text.find_last_not_of(whitespace);
  return text.substr(start, end - start + 1);
}

// Removes a trailing `// comment` that is not inside a quoted string.
std::string stripComment(const std::string& line) {
  bool inQuotes = false;
  for (std::string::size_type i = 0; i + 1 < line.size(); ++i) {
    if (line[i] == '"') {
      inQuotes = !inQuotes;
      continue;
    }
    if (!inQuotes && line[i] == '/' && line[i + 1] == '/') {
      return trim(line.substr(0, i));
    }
  }
  return line;
}

void appendToken(std::vector<Token>& tokens, TokenType type, const std::string& text, uint32_t line,
                 uint32_t column) {
  Token token;
  token.type = type;
  token.text = text;
  token.line = line;
  token.column = column;
  tokens.push_back(token);
}

bool startsWith(const std::string& text, const std::string& prefix) {
  return text.rfind(prefix, 0) == 0;
}

bool parseQuotedString(const std::string& line, const std::string& prefix, std::string& value) {
  if (!startsWith(line, prefix + " \"")) {
    return false;
  }

  const std::string::size_type firstQuote = line.find('"');
  const std::string::size_type lastQuote = line.find_last_of('"');
  if (firstQuote == std::string::npos || lastQuote == std::string::npos || lastQuote <= firstQuote) {
    return false;
  }

  value = line.substr(firstQuote + 1, lastQuote - firstQuote - 1);
  return true;
}

bool parseBlockHeader(const std::string& line, const std::string& keyword, std::string& name) {
  if (!startsWith(line, keyword + " ")) return false;
  std::string r = trim(line.substr(keyword.length()));
  if (r.empty()) return false;
  size_t b = r.find('{');
  if (b == std::string::npos) return false;
  name = trim(r.substr(0, b));
  return !name.empty();
}

// Matches `<keyword> = <expression>` with optional spaces around `=`.
bool parseProperty(const std::string& line, const char* keyword, std::string& expression,
                   uint32_t& expressionColumn) {
  const std::string key(keyword);
  if (!startsWith(line, key)) return false;
  std::string::size_type pos = key.size();
  while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
  if (pos >= line.size() || line[pos] != '=') return false;
  // Reject `==` so comparisons never masquerade as assignments.
  if (pos + 1 < line.size() && line[pos + 1] == '=') return false;
  ++pos;
  while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
  expression = trim(line.substr(pos));
  expressionColumn = static_cast<uint32_t>(pos + 1U);
  return !expression.empty();
}

bool isBlockOpener(const std::string& trimmed, const char* keyword) {
  const std::string key(keyword);
  if (trimmed == key + " {" || trimmed == key + "{") return true;
  return startsWith(trimmed, key + " ") && trimmed.back() == '{' &&
         trim(trimmed.substr(key.size(), trimmed.size() - key.size() - 1)).empty();
}

void tokenizeForHeader(std::vector<Token>& tokens, const std::string& trimmed, uint32_t lineNumber) {
  appendToken(tokens, TokenType::kKeywordFor, "for", lineNumber, 1U);

  std::string header = trim(trimmed.substr(4));  // after "for "
  bool hasBrace = false;
  if (!header.empty() && header.back() == '{') {
    header = trim(header.substr(0, header.length() - 1));
    hasBrace = true;
  }

  std::string::size_type pos = 0;
  int clauseIndex = 0;
  std::string loopVarName;
  while (pos < header.length() && clauseIndex < 3) {
    const std::string::size_type semi = header.find(';', pos);
    std::string clause;
    if (semi == std::string::npos) {
      clause = trim(header.substr(pos));
      pos = header.length();
    } else {
      clause = trim(header.substr(pos, semi - pos));
      pos = semi + 1;
    }

    const uint32_t column = static_cast<uint32_t>(trimmed.find(clause) + 1U);

    if (clauseIndex == 1) {
      // Condition clause: <var> <op> <bound>. Check two-char operators first.
      const char* ops[] = {"<=", ">=", "<", ">"};
      std::string op;
      std::string::size_type opPos = std::string::npos;
      for (const char* candidate : ops) {
        const std::string::size_type found = clause.find(candidate);
        if (found != std::string::npos) {
          opPos = found;
          op = candidate;
          break;
        }
      }
      if (opPos != std::string::npos) {
        appendToken(tokens, TokenType::kIdentifier, trim(clause.substr(0, opPos)), lineNumber, column);
        appendToken(tokens, TokenType::kUnknown, op, lineNumber, column);
        appendToken(tokens, TokenType::kExpression, trim(clause.substr(opPos + op.length())), lineNumber,
                    column);
      } else {
        appendToken(tokens, TokenType::kUnknown, clause, lineNumber, column);
      }
    } else {
      const std::string::size_type eqPos = clause.find('=');
      if (eqPos != std::string::npos) {
        const std::string varName = trim(clause.substr(0, eqPos));
        const std::string expr = trim(clause.substr(eqPos + 1));
        if (clauseIndex == 0) loopVarName = varName;

        appendToken(tokens, TokenType::kIdentifier, varName, lineNumber, column);
        appendToken(tokens, TokenType::kEquals, "=", lineNumber, column);

        bool compoundStep = false;
        if (clauseIndex == 2 && !loopVarName.empty()) {
          for (const char* sign : {" + ", " - "}) {
            const std::string prefix = loopVarName + sign;
            if (startsWith(expr, prefix)) {
              // `k = k + N` / `k = k - N` → ident, sign, N
              appendToken(tokens, TokenType::kIdentifier, loopVarName, lineNumber, column);
              appendToken(tokens, TokenType::kUnknown, std::string(1, sign[1]), lineNumber, column);
              appendToken(tokens, TokenType::kExpression, trim(expr.substr(prefix.length())), lineNumber,
                          column);
              compoundStep = true;
              break;
            }
          }
        }
        if (!compoundStep) {
          appendToken(tokens, TokenType::kExpression, expr, lineNumber, column);
        }
      } else {
        appendToken(tokens, TokenType::kUnknown, clause, lineNumber, column);
      }
    }
    ++clauseIndex;

    if (semi != std::string::npos) {
      appendToken(tokens, TokenType::kSemicolon, ";", lineNumber, column);
    }
  }

  appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
  if (hasBrace) {
    appendToken(tokens, TokenType::kLeftBrace, "{", lineNumber,
                static_cast<uint32_t>(trimmed.find('{') + 1U));
    appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
  }
}

// The same lines std::getline would give, without the string stream: iostreams pull ~180 KB of
// locale code into an image that has 1.5 MB to live in.
std::vector<std::string> splitLines(const std::string& source) {
  std::vector<std::string> lines;
  size_t start = 0;
  while (start < source.size()) {
    size_t end = source.find('\n', start);
    if (end == std::string::npos) {
      end = source.size();
    }

    std::string line = source.substr(start, end - start);
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    lines.push_back(std::move(line));
    start = end + 1U;
  }
  return lines;
}

}  // namespace

bool Lexer::tokenize(const std::string& source, std::vector<Token>& tokens,
                     std::vector<lamp::live::Diagnostic>& diagnostics) const {
  const std::vector<std::string> lines = splitLines(source);

  for (size_t index = 0; index < lines.size(); ++index) {
    const uint32_t lineNumber = static_cast<uint32_t>(index + 1U);
    const std::string trimmed = stripComment(trim(lines[index]));
    if (trimmed.empty()) {
      appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
      continue;
    }

    std::string value;
    if (parseQuotedString(trimmed, "effect", value)) {
      appendToken(tokens, TokenType::kKeywordEffect, "effect", lineNumber, 1U);
      appendToken(tokens, TokenType::kString, value, lineNumber, 8U);
      appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
      continue;
    }

    if (startsWith(trimmed, "text ")) {
      const std::string rest = trim(trimmed.substr(5));
      const std::string::size_type quoteStart = rest.find('"');
      const std::string::size_type quoteEnd = rest.rfind('"');
      if (quoteStart != std::string::npos && quoteEnd != std::string::npos && quoteEnd > quoteStart) {
        const std::string name = trim(rest.substr(0, quoteStart));
        const std::string content = rest.substr(quoteStart + 1, quoteEnd - quoteStart - 1);
        if (!name.empty()) {
          appendToken(tokens, TokenType::kKeywordText, "text", lineNumber, 1U);
          appendToken(tokens, TokenType::kIdentifier, name, lineNumber, 6U);
          appendToken(tokens, TokenType::kString, content, lineNumber,
                      static_cast<uint32_t>(trimmed.find('"') + 2U));
          appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
          continue;
        }
      }
    }

    if (parseBlockHeader(trimmed, "sprite", value)) {
      // value may be "mario" or "mario palette mario_pal"
      std::string spriteName = value;
      std::string paletteName;

      size_t palPos = spriteName.find(" palette ");
      if (palPos != std::string::npos) {
        paletteName = trim(spriteName.substr(palPos + 9));
        spriteName = trim(spriteName.substr(0, palPos));
      }

      appendToken(tokens, TokenType::kKeywordSprite, "sprite", lineNumber, 1U);
      appendToken(tokens, TokenType::kIdentifier, spriteName, lineNumber, 8U);
      if (!paletteName.empty()) {
        appendToken(tokens, TokenType::kKeywordPalette, "palette", lineNumber,
                    static_cast<uint32_t>(trimmed.find("palette") + 1U));
        appendToken(tokens, TokenType::kIdentifier, paletteName, lineNumber,
                    static_cast<uint32_t>(trimmed.find(paletteName) + 1U));
      }
      appendToken(tokens, TokenType::kLeftBrace, "{", lineNumber,
                  static_cast<uint32_t>(trimmed.find('{') + 1U));
      appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);

      // Scan ahead to determine sprite style: single-bitmap or multi-frame
      size_t peekIndex = index + 1;
      while (peekIndex < lines.size() && stripComment(trim(lines[peekIndex])).empty()) {
        ++peekIndex;
      }
      std::string peekLine = (peekIndex < lines.size()) ? stripComment(trim(lines[peekIndex])) : "";

      if (startsWith(peekLine, "frame ")) {
        // Multi-frame sprite mode
        int braceDepth = 1;  // We already consumed the opening {
        for (++index; index < lines.size() && braceDepth > 0; ++index) {
          const uint32_t frameLineNumber = static_cast<uint32_t>(index + 1U);
          const std::string frameTrimmed = stripComment(trim(lines[index]));
          if (frameTrimmed.empty()) {
            appendToken(tokens, TokenType::kNewline, "", frameLineNumber, 1U);
            continue;
          }
          if (frameTrimmed == "}") {
            appendToken(tokens, TokenType::kRightBrace, "}", frameLineNumber, 1U);
            appendToken(tokens, TokenType::kNewline, "", frameLineNumber, 1U);
            --braceDepth;
            continue;
          }
          if (startsWith(frameTrimmed, "frame ")) {
            std::string frameName;
            if (!parseBlockHeader(frameTrimmed, "frame", frameName)) {
              diagnostics.push_back(makeDiagnostic(frameLineNumber, 1U,
                                                   "Ожидалось имя кадра после frame"));
              return false;
            }
            appendToken(tokens, TokenType::kKeywordFrame, "frame", frameLineNumber, 1U);
            appendToken(tokens, TokenType::kIdentifier, frameName, frameLineNumber, 7U);
            appendToken(tokens, TokenType::kLeftBrace, "{", frameLineNumber,
                        static_cast<uint32_t>(frameTrimmed.find('{') + 1U));
            appendToken(tokens, TokenType::kNewline, "", frameLineNumber, 1U);
            ++braceDepth;  // Account for frame's opening brace
            continue;
          }
          if (frameTrimmed == "bitmap \"\"\"") {
            std::string bitmap;
            bool closed = false;
            for (++index; index < lines.size(); ++index) {
              const std::string bitmapLine = lines[index];
              if (trim(bitmapLine) == "\"\"\"") {
                closed = true;
                break;
              }
              if (!bitmap.empty()) {
                bitmap += '\n';
              }
              bitmap += trim(bitmapLine);
            }
            if (!closed) {
              diagnostics.push_back(makeDiagnostic(frameLineNumber, 1U,
                                                   "Не закрыт bitmap блок"));
              return false;
            }
            appendToken(tokens, TokenType::kKeywordBitmap, "bitmap", frameLineNumber, 1U);
            appendToken(tokens, TokenType::kMultilineString, bitmap, frameLineNumber, 8U);
            appendToken(tokens, TokenType::kNewline, "",
                        static_cast<uint32_t>(index + 1U), 1U);
            continue;
          }
          // Unknown content inside sprite body
          diagnostics.push_back(makeDiagnostic(frameLineNumber, 1U,
                                               "Неожиданный токен в sprite: " + frameTrimmed));
          return false;
        }
        // The for-loop's ++index already moved past the sprite's closing brace;
        // step back so the outer loop's ++index lands on the next line.
        --index;
      } else {
        // Single-bitmap path; also handle inline: sprite dot { bitmap """ # """ }
        size_t bp = trimmed.find('{');
        std::string ab = trim(trimmed.substr(bp + 1));
        if (startsWith(ab, "bitmap \"\"\"") && ab.size() > 10) {
          size_t eq = ab.rfind("\"\"\"", std::string::npos);
          if (eq != std::string::npos && eq >= 10) {
            appendToken(tokens, TokenType::kKeywordBitmap, "bitmap", lineNumber, 1U);
            appendToken(tokens, TokenType::kMultilineString, trim(ab.substr(10, eq - 10)), lineNumber, 1U);
            appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
            appendToken(tokens, TokenType::kRightBrace, "}", lineNumber, 1U);
            appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
          }
        }
      }
      continue;
    }

    if (isBlockOpener(trimmed, "clock")) {
      appendToken(tokens, TokenType::kKeywordClock, "clock", lineNumber, 1U);
      appendToken(tokens, TokenType::kLeftBrace, "{", lineNumber,
                  static_cast<uint32_t>(trimmed.find('{') + 1U));
      appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
      continue;
    }

    if (isBlockOpener(trimmed, "canvas")) {
      appendToken(tokens, TokenType::kKeywordCanvas, "canvas", lineNumber, 1U);
      appendToken(tokens, TokenType::kLeftBrace, "{", lineNumber,
                  static_cast<uint32_t>(trimmed.find('{') + 1U));
      appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
      continue;
    }

    if (startsWith(trimmed, "palette ")) {
      std::string paletteName;
      if (!parseBlockHeader(trimmed, "palette", paletteName)) {
        diagnostics.push_back(makeDiagnostic(lineNumber, 1U,
                                             "Ожидалось имя палитры после palette"));
        return false;
      }
      appendToken(tokens, TokenType::kKeywordPalette, "palette", lineNumber, 1U);
      appendToken(tokens, TokenType::kIdentifier, paletteName, lineNumber, 9U);
      appendToken(tokens, TokenType::kLeftBrace, "{", lineNumber,
                  static_cast<uint32_t>(trimmed.find('{') + 1U));
      appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);

      // Parse palette body: <char> = <color expr> per line
      for (++index; index < lines.size(); ++index) {
        const uint32_t palLine = static_cast<uint32_t>(index + 1U);
        const std::string palTrimmed = stripComment(trim(lines[index]));
        if (palTrimmed.empty()) {
          appendToken(tokens, TokenType::kNewline, "", palLine, 1U);
          continue;
        }
        if (palTrimmed == "}") {
          appendToken(tokens, TokenType::kRightBrace, "}", palLine, 1U);
          appendToken(tokens, TokenType::kNewline, "", palLine, 1U);
          break;
        }
        // Parse: <char> = <expression>
        const std::string::size_type eq = palTrimmed.find('=');
        if (eq != std::string::npos && eq >= 1) {
          const std::string key = trim(palTrimmed.substr(0, eq));
          const std::string expr = trim(palTrimmed.substr(eq + 1));
          appendToken(tokens, TokenType::kIdentifier, key, palLine, 1U);
          appendToken(tokens, TokenType::kEquals, "=", palLine, static_cast<uint32_t>(eq + 1U));
          appendToken(tokens, TokenType::kExpression, expr, palLine,
                      static_cast<uint32_t>(palTrimmed.find(expr) + 1U));
          appendToken(tokens, TokenType::kNewline, "", palLine, 1U);
        } else {
          diagnostics.push_back(makeDiagnostic(palLine, 1U,
                                               "Ожидалась запись палитры вида K = rgb(...)"));
          return false;
        }
      }
      continue;
    }

    if (startsWith(trimmed, "for ")) {
      tokenizeForHeader(tokens, trimmed, lineNumber);
      continue;
    }

    if (startsWith(trimmed, "layer ") && trimmed.back() == '{') {
      std::string value;
      if (parseBlockHeader(trimmed, "layer", value)) {
        appendToken(tokens, TokenType::kKeywordLayer, "layer", lineNumber, 1U);
        appendToken(tokens, TokenType::kIdentifier, value, lineNumber, 7U);
        appendToken(tokens, TokenType::kLeftBrace, "{", lineNumber,
                    static_cast<uint32_t>(trimmed.find('{') + 1U));
        appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
      }
      continue;
    }

    if (trimmed == "}") {
      appendToken(tokens, TokenType::kRightBrace, "}", lineNumber, 1U);
      appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
      continue;
    }

    if (trimmed == "bitmap \"\"\"") {
      std::string bitmap;
      bool closed = false;
      for (++index; index < lines.size(); ++index) {
        const std::string bitmapLine = lines[index];
        if (trim(bitmapLine) == "\"\"\"") {
          closed = true;
          break;
        }

        if (!bitmap.empty()) {
          bitmap += '\n';
        }
        bitmap += trim(bitmapLine);
      }

      if (!closed) {
        diagnostics.push_back(makeDiagnostic(lineNumber, 1U, "Не закрыт bitmap блок"));
        return false;
      }

      appendToken(tokens, TokenType::kKeywordBitmap, "bitmap", lineNumber, 1U);
      appendToken(tokens, TokenType::kMultilineString, bitmap, lineNumber, 8U);
      appendToken(tokens, TokenType::kNewline, "", static_cast<uint32_t>(index + 1U), 1U);
      continue;
    }

    if (startsWith(trimmed, "use ")) {
      appendToken(tokens, TokenType::kKeywordUse, "use", lineNumber, 1U);
      appendToken(tokens, TokenType::kIdentifier, trim(trimmed.substr(4)), lineNumber, 5U);
      appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
      continue;
    }

    if (startsWith(trimmed, "color ")) {
      appendToken(tokens, TokenType::kKeywordColor, "color", lineNumber, 1U);
      appendToken(tokens, TokenType::kExpression, trim(trimmed.substr(6)), lineNumber, 7U);
      appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
      continue;
    }

    const struct PropertyRule {
      const char* keyword;
      TokenType tokenType;
    } propertyRules[] = {{"x", TokenType::kKeywordX},
                         {"y", TokenType::kKeywordY},
                         {"scale", TokenType::kKeywordScale},
                         {"rotation", TokenType::kKeywordRotation},
                         {"blend", TokenType::kKeywordBlend},
                         {"visible", TokenType::kKeywordVisible},
                         {"frame", TokenType::kKeywordFrame},
                         {"z", TokenType::kKeywordZ},
                         {"enabled", TokenType::kIdentifier},
                         {"alpha", TokenType::kIdentifier},
                         {"smooth", TokenType::kIdentifier},
                         {"fade", TokenType::kIdentifier}};

    bool matchedProperty = false;
    for (const PropertyRule& rule : propertyRules) {
      std::string expression;
      uint32_t expressionColumn = 1U;
      if (!parseProperty(trimmed, rule.keyword, expression, expressionColumn)) {
        continue;
      }

      appendToken(tokens, rule.tokenType, rule.keyword, lineNumber, 1U);
      appendToken(tokens, TokenType::kEquals, "=", lineNumber,
                  static_cast<uint32_t>(trimmed.find('=') + 1U));
      appendToken(tokens, TokenType::kExpression, expression, lineNumber, expressionColumn);
      appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
      matchedProperty = true;
      break;
    }
    if (matchedProperty) {
      continue;
    }

    const std::string::size_type spaceIndex = trimmed.find(' ');
    const std::string keyword = spaceIndex == std::string::npos ? trimmed : trimmed.substr(0, spaceIndex);
    appendToken(tokens, TokenType::kUnknown, keyword, lineNumber, 1U);
    appendToken(tokens, TokenType::kNewline, "", lineNumber, 1U);
  }

  appendToken(tokens, TokenType::kEof, "", static_cast<uint32_t>(lines.size() + 1U), 1U);
  return true;
}

}  // namespace lamp::live::dsl
