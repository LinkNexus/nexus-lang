#pragma once

#include <cstdint>
#include <string_view>
#include <utility>

namespace nexus {

enum class TokenKind {
  Fn,
  Identifier,
  IntLiteral,
  LParen,
  RParen,
  LBrace,
  RBrace,
  Semicolon,
  Comma,
  Colon,
  Eof,
};

struct Location {
  std::uint32_t line{1};
  std::uint32_t column{1};
  std::uint32_t offset{};
};

struct Token {
  std::string_view text{};
  Location location{};
  TokenKind kind{TokenKind::Eof};
};

inline std::string_view token_kind_to_string(TokenKind kind) {
  switch (kind) {
  case TokenKind::Fn:
    return "'fn'";
  case TokenKind::Identifier:
    return "identifier";
  case TokenKind::IntLiteral:
    return "integer literal";
  case TokenKind::LParen:
    return "'('";
  case TokenKind::RParen:
    return "')'";
  case TokenKind::LBrace:
    return "'{'";
  case TokenKind::RBrace:
    return "'}'";
  case TokenKind::Semicolon:
    return "';'";
  case TokenKind::Comma:
    return "','";
  case TokenKind::Colon:
    return "':'";
  case TokenKind::Eof:
    return "end of file";
  }

  std::unreachable();
}

} // namespace nexus
