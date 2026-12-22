#pragma once

#include "frontend/ast.hpp"
#include "frontend/diagnostics.hpp"
#include <expected>

namespace nexus {

class Parser {
private:
  const std::vector<Token> &tokens_;
  std::size_t index_{0};
  std::uint32_t next_id{0};

private:
  const Token &peek() const;
  bool check(TokenKind kind) const;
  const Token &advance();
  const Token &expect(TokenKind kind);

  std::uint32_t next_node_id();

  FnDecl parse_fn_decl();
  std::vector<Stmt> parse_block();
  Stmt parse_stmt();
  Stmt parse_expr_stmt();
  Expr parse_expr();
  Expr parse_postfix_expr();
  Expr parse_unary_expr();
  Expr parse_multiplicative_expr();
  Expr parse_additive_expr();
  Expr parse_primary_expr();
  std::vector<Expr> parse_args_list();

public:
  Parser(const std::vector<Token> &tokens);

  std::expected<Module, Diagnostic> parse();
};
} // namespace nexus
