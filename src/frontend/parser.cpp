#include "frontend/parser.hpp"
#include "frontend/ast.hpp"
#include <format>

namespace {
class ParseError : public std::exception {
private:
  nexus::Diagnostic diagnostic_{};

public:
  explicit ParseError(nexus::Diagnostic diagnostic) : diagnostic_{diagnostic} {}

  const char *what() const noexcept override { return diagnostic_.message.c_str(); }

  [[nodiscard]] const nexus::Diagnostic &diagnostic() const { return diagnostic_; }
};

nexus::UnaryOp from_token_kind(nexus::TokenKind kind) {
  using enum nexus::TokenKind;

  assert(
      (kind == Plus || kind == Minus || kind == Exclamation) &&
      "invalid token kind for unary operator"
  );

  switch (kind) {
  case Plus:
    return nexus::UnaryOp::Plus;
  case Minus:
    return nexus::UnaryOp::Minus;
  case Exclamation:
    return nexus::UnaryOp::Not;
  default:
    std::unreachable();
  }
}
} // namespace

namespace nexus {
Parser::Parser(const std::vector<Token> &tokens) : tokens_{tokens} {}

const Token &Parser::peek() const {
  return tokens_[index_];
}

bool Parser::check(TokenKind kind) const {
  return peek().kind == kind;
}

const Token &Parser::advance() {
  const auto &token = peek();

  if (!check(TokenKind::Eof)) {
    index_++;
  }

  return token;
}

const Token &Parser::expect(TokenKind kind) {
  if (!check(kind)) {
    throw ParseError({
        .level = DiagnosticLevel::Error,
        .location = peek().location,
        .message = std::format(
            "expected {}, but got {}", token_kind_to_string(kind), token_kind_to_string(peek().kind)
        ),
    });
  }

  return advance();
}

std::uint32_t Parser::next_node_id() {
  return next_id++;
}

Expr Parser::parse_primary_expr() {
  if (check(TokenKind::IntLiteral)) {
    const auto &token = advance();

    Expr expr{};
    expr.id = next_node_id();
    expr.location = token.location;
    expr.kind = IntExpr{std::string{token.text}};

    return expr;
  }

  if (check(TokenKind::True) || check(TokenKind::False)) {
    const auto &token = advance();

    Expr expr{};
    expr.id = next_node_id();
    expr.location = token.location;
    expr.kind = BoolExpr{token.kind == TokenKind::True ? true : false};

    return expr;
  }

  if (check(TokenKind::Identifier)) {
    const auto &token = advance();

    Expr expr{};
    expr.id = next_node_id();
    expr.location = token.location;
    expr.kind = IdentExpr{std::string{token.text}};

    return expr;
  }

  if (check(TokenKind::LParen)) {
    advance();

    Expr expr = parse_expr();

    expect(TokenKind::RParen);

    return expr;
  }

  throw ParseError({
      .level = DiagnosticLevel::Error,
      .location = peek().location,
      .message = std::format("expected expression, but got {}", token_kind_to_string(peek().kind)),
  });
}

std::vector<Expr> Parser::parse_args_list() {
  std::vector<Expr> args{};

  args.push_back(parse_expr());

  while (check(TokenKind::Comma)) {
    advance();
    args.push_back(parse_expr());
  }

  return args;
}

Expr Parser::parse_postfix_expr() {
  auto expr = parse_primary_expr();

  while (check(TokenKind::LParen)) {
    advance();

    CallExpr callExpr{};
    callExpr.callee = std::make_unique<Expr>(std::move(expr));

    if (!check(TokenKind::RParen)) {
      callExpr.args = parse_args_list();
    }

    expect(TokenKind::RParen);

    Expr res{};
    res.id = next_node_id();
    res.location = callExpr.callee->location;
    res.kind = std::move(callExpr);

    expr = std::move(res);
  }

  return expr;
}

Expr Parser::parse_unary_expr() {
  if (check(TokenKind::Plus) || check(TokenKind::Minus) || check(TokenKind::Exclamation)) {
    const auto &opToken = advance();
    UnaryOp op = from_token_kind(opToken.kind);

    auto oprand = parse_unary_expr();
    Expr res{};
    res.id = next_node_id();
    res.location = opToken.location;
    res.kind = UnaryExpr{
        .op = op,
        .operand = std::make_unique<Expr>(std::move(oprand)),
    };

    return res;
  }

  return parse_postfix_expr();
}

Expr Parser::parse_multiplicative_expr() {
  auto lhs = parse_unary_expr();

  while (check(TokenKind::Multiply) || check(TokenKind::Divide) || check(TokenKind::Percent)) {
    const auto &opToken = advance();
    BinaryOp op;

    switch (opToken.kind) {
    case TokenKind::Multiply:
      op = BinaryOp::Multiply;
      break;
    case TokenKind::Divide:
      op = BinaryOp::Divide;
      break;
    case TokenKind::Percent:
      op = BinaryOp::Modulo;
      break;
    default:
      std::unreachable();
      break;
    }

    auto rhs = parse_unary_expr();
    Expr res{};
    res.location = lhs.location;
    res.id = next_node_id();
    res.kind = BinaryExpr{
        .op = op,
        .op_location = opToken.location,
        .lhs = std::make_unique<Expr>(std::move(lhs)),
        .rhs = std::make_unique<Expr>(std::move(rhs)),
    };

    lhs = std::move(res);
  }

  return lhs;
}

Expr Parser::parse_additive_expr() {
  auto lhs = parse_multiplicative_expr();

  while (check(TokenKind::Plus) || check(TokenKind::Minus)) {
    const auto &opToken = advance();
    const auto op = (opToken.kind == TokenKind::Plus) ? BinaryOp::Plus : BinaryOp::Minus;

    auto rhs = parse_multiplicative_expr();
    Expr res{};
    res.location = lhs.location;
    res.id = next_node_id();
    res.kind = BinaryExpr{
        .op = op,
        .op_location = opToken.location,
        .lhs = std::make_unique<Expr>(std::move(lhs)),
        .rhs = std::make_unique<Expr>(std::move(rhs)),
    };

    lhs = std::move(res);
  }

  return lhs;
}

Expr Parser::parse_expr() {
  return parse_additive_expr();
}

Stmt Parser::parse_expr_stmt() {
  Stmt stmt{};
  stmt.id = next_node_id();
  stmt.location = peek().location;

  ExprStmt exprStmt{};
  exprStmt.expr = parse_expr();

  expect(TokenKind::Semicolon);

  stmt.kind = std::move(exprStmt);
  return stmt;
}

Stmt Parser::parse_stmt() {
  return parse_expr_stmt();
}

std::vector<Stmt> Parser::parse_block() {
  expect(TokenKind::LBrace);

  std::vector<Stmt> stmts{};

  while (!check(TokenKind::RBrace)) {
    if (check(TokenKind::Eof)) {
      throw ParseError({
          .level = DiagnosticLevel::Error,
          .location = peek().location,
          .message = std::format(
              "expected {}, but got {}",
              token_kind_to_string(TokenKind::RBrace),
              token_kind_to_string(peek().kind)
          ),
      });
    }

    stmts.push_back(parse_stmt());
  }

  expect(TokenKind::RBrace);
  return stmts;
}

FnDecl Parser::parse_fn_decl() {
  const auto &fnToken = expect(TokenKind::Fn);
  const auto &identToken = expect(TokenKind::Identifier);

  FnDecl fnDelc{};
  fnDelc.id = next_node_id();
  fnDelc.location = fnToken.location;
  fnDelc.name = std::string{identToken.text};

  expect(TokenKind::LParen);
  expect(TokenKind::RParen);

  fnDelc.body = parse_block();
  return fnDelc;
}

std::expected<Module, Diagnostic> Parser::parse() {
  Module module{};

  while (!check(TokenKind::Eof)) {
    try {
      module.fns.push_back(parse_fn_decl());
    } catch (const ParseError &error) {
      return std::unexpected(error.diagnostic());
    }
  }

  return module;
}

} // namespace nexus
