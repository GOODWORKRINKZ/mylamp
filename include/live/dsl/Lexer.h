#pragma once

#include <stdint.h>

#include <string>
#include <vector>

#include "live/Diagnostic.h"
#include "live/dsl/Token.h"

namespace lamp::live::dsl {

// Takes a program apart one statement at a time. All of its tokens together take ten times the
// memory of its text, and the lamp has no such room.
class Lexer {
 public:
  // `source` is read in place and has to outlive the lexer.
  explicit Lexer(const std::string& source);

  // Replaces `tokens` with the next statement: a line, or a whole sprite or palette. After the
  // last one it is kEof, however many times it is asked for. False when the text cannot be read.
  bool next(std::vector<Token>& tokens, std::vector<lamp::live::Diagnostic>& diagnostics);

 private:
  size_t lineCount() const { return lineStarts_.size(); }
  std::string line(size_t index) const;
  bool readStatement(std::vector<Token>& tokens, std::vector<lamp::live::Diagnostic>& diagnostics);

  const std::string& source_;
  std::vector<uint32_t> lineStarts_;
  size_t index_ = 0;  // the line to read
};

}  // namespace lamp::live::dsl
