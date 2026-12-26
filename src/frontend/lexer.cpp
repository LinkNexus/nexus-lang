#include "frontend/lexer.hpp"
#include "frontend/token.hpp"
#include "helpers.hpp"
#include <format>
#include <variant>

namespace {
bool is_digit(unsigned char c) {
  return c >= '0' && c <= '9';
}

bool is_alpha(unsigned char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool is_alphanum(unsigned char c) {
  return is_alpha(c) || is_digit(c);
}
} // namespace

namespace nexus {
std::optional<char> Lexer::peek(uint32_t offset) {
  auto index = current_location_.offset + offset;
  if (index >= source_.size())
    return std::nullopt;

  return source_[index];
}

void Lexer::advance() {
  if (is_at_end())
    return;

  auto c = source_[current_location_.offset];
  if (c == '\n') {
    current_location_.line++;
    current_location_.column = 1;
  } else
    current_location_.column++;

  current_location_.offset++;
}

bool Lexer::is_at_end() {
  return current_location_.offset >= source_.size();
}

void Lexer::skip_whitespaces() {
  while (true) {
    auto c = peek();
    if (!c)
      return;

    switch (*c) {
    case ' ':
    case '\r':
    case '\t':
    case '\n':
      advance();
      break;
    default:
      return;
    }
  }
}

Token Lexer::make_single(TokenKind kind) {
  const auto start = current_location_;
  advance();
  return {
      .text = source_.substr(start.offset, current_location_.offset - start.offset),
      .location = start,
      .kind = kind,
  };
}

Diagnostic Lexer::make_diagnostic(const std::string_view message, DiagnosticLevel level) {
  const auto start = current_location_;
  advance();
  return {
      .level = level,
      .location = start,
      .message = std::string(message),
  };
}

Token Lexer::read_number() {
  const auto start = current_location_;
  const auto getDigits = [this]() {
    while (true) {
      const auto c = peek();
      if (!c || !is_digit(*c))
        break;
      advance();
    }
  };

  getDigits();

  return Token{
      .text = source_.substr(start.offset, current_location_.offset - start.offset),
      .location = start,
      .kind = TokenKind::IntLiteral,
  };
}

Token Lexer::read_identifier_or_keyword() {
  const auto start = current_location_;

  while (true) {
    const auto c = peek();
    if (!c || (c != '_' && !is_alphanum(*c)))
      break;
    advance();
  }

  const auto text = source_.substr(start.offset, current_location_.offset - start.offset);

  TokenKind kind = TokenKind::Identifier;

  if (text == "fn")
    kind = TokenKind::Fn;
  else if (text == "true")
    kind = TokenKind::True;
  else if (text == "false")
    kind = TokenKind::False;

  return Token{
      .text = text,
      .location = start,
      .kind = kind,
  };
}

std::variant<Token, Diagnostic> Lexer::next_token() {
  skip_whitespaces();

  auto c = peek();

  if (!c) {
    return Token{
        .location = current_location_,
        .kind = TokenKind::Eof,
    };
  }

  switch (*c) {
  case '{':
    return make_single(TokenKind::LBrace);
  case '}':
    return make_single(TokenKind::RBrace);
  case '(':
    return make_single(TokenKind::LParen);
  case ')':
    return make_single(TokenKind::RParen);
  case ';':
    return make_single(TokenKind::Semicolon);
  case ',':
    return make_single(TokenKind::Comma);
  case ':':
    return make_single(TokenKind::Colon);
  case '+':
    return make_single(TokenKind::Plus);
  case '-':
    return make_single(TokenKind::Minus);
  case '*':
    return make_single(TokenKind::Multiply);
  case '/':
    return make_single(TokenKind::Divide);
  case '%':
    return make_single(TokenKind::Percent);
  case '!':
    return make_single(TokenKind::Exclamation);
  default:
    if (is_digit(*c))
      return read_number();

    if (is_alpha(*c) || *c == '_')
      return read_identifier_or_keyword();

    return make_diagnostic(std::format("unexpected character '{}'", *c));
  }
}

Lexer::Lexer(const std::string_view source) : source_{source} {}

Lexer::Result Lexer::lex() {
  std::vector<Token> tokens{};
  std::vector<Diagnostic> diagnostics{};
  Token token;

  do {
    std::visit(
        overloaded{
            [&token, &tokens](Token &&t) {
              token = t;
              tokens.push_back(std::move(t));
            },
            [&diagnostics](Diagnostic &&d) { diagnostics.push_back(std::move(d)); }
        },
        next_token()
    );
  } while (token.kind != TokenKind::Eof);

  return {
      .tokens = tokens,
      .diagnostics = diagnostics,
  };
}
} // namespace nexus
