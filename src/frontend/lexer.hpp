#pragma once

#include "frontend/diagnostics.hpp"
#include "frontend/token.hpp"
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

namespace nexus {
class Lexer {
private:
  const std::string_view source_{};
  Location current_location_{};

private:
  std::optional<char> peek(uint32_t offset = 0);

  void advance();

  bool is_at_end();

  void skip_whitespaces();

  Token make_single(TokenKind kind);

  Diagnostic
  make_diagnostic(const std::string_view message, DiagnosticLevel level = DiagnosticLevel::Error);

  Token read_number();

  Token read_identifier_or_keyword();

  std::variant<Token, Diagnostic> next_token();

public:
  struct Result {
    std::vector<Token> tokens{};
    std::vector<Diagnostic> diagnostics{};
  };

public:
  Lexer(const std::string_view source);

  Result lex();
};
} // namespace nexus
