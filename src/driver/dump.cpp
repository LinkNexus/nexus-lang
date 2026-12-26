#include "driver/dump.hpp"

#include "helpers.hpp"

#include <format>
#include <print>
#include <string>
#include <string_view>
#include <utility>

namespace nexus::driver {

namespace {

// Names for the token dump. Not token_kind_to_string(): that one is worded
// for error messages ("integer literal"), this one names the enum values.
std::string_view kind_name(TokenKind kind) {
  using enum TokenKind;
  switch (kind) {
  case Fn:
    return "Fn";
  case Identifier:
    return "Identifier";
  case IntLiteral:
    return "IntLiteral";
  case LParen:
    return "LParen";
  case RParen:
    return "RParen";
  case LBrace:
    return "LBrace";
  case RBrace:
    return "RBrace";
  case Semicolon:
    return "Semicolon";
  case Comma:
    return "Comma";
  case Colon:
    return "Colon";
  case Plus:
    return "Plus";
  case Minus:
    return "Minus";
  case Multiply:
    return "Multiply";
  case Divide:
    return "Divide";
  case Exclamation:
    return "Exclamation";
  case Percent:
    return "Percent";
  case True:
    return "True";
  case False:
    return "False";
  case Eof:
    return "Eof";
  }
  std::unreachable();
}

std::string position(const Location &location) {
  return std::format("{}:{}", location.line, location.column);
}

std::string indent(int depth) {
  return std::string(static_cast<std::size_t>(depth) * 2, ' ');
}

// `label` prefixes the node's line, e.g. "callee: ", so the role of each child
// is visible without counting positions.
void dump_expr(std::FILE *out, const Expr &expr, int depth, std::string_view label) {
  std::visit(
      overloaded{
          [&](const IntExpr &e) {
            std::println(
                out, "{}{}IntExpr '{}' {}", indent(depth), label, e.text, position(expr.location)
            );
          },
          [&](const BoolExpr &e) {
            std::println(
                out,
                "{}{}BoolExpr {} {}",
                indent(depth),
                label,
                e.value ? "true" : "false",
                position(expr.location)
            );
          },
          [&](const IdentExpr &e) {
            std::println(
                out, "{}{}IdentExpr '{}' {}", indent(depth), label, e.name, position(expr.location)
            );
          },
          [&](const CallExpr &e) {
            std::println(out, "{}{}CallExpr {}", indent(depth), label, position(expr.location));
            if (e.callee) {
              dump_expr(out, *e.callee, depth + 1, "callee: ");
            } else {
              std::println(out, "{}callee: <null>", indent(depth + 1));
            }
            for (const Expr &arg : e.args) {
              dump_expr(out, arg, depth + 1, "arg: ");
            }
          },
          [&](const UnaryExpr &e) {
            std::println(
                out,
                "{}{}UnaryExpr '{}' {}",
                indent(depth),
                label,
                to_string(e.op),
                position(expr.location)
            );
            dump_expr(out, *e.operand, depth + 1, "operand: ");
          },
          [&](const BinaryExpr &e) {
            std::println(
                out,
                "{}{}BinaryExpr '{}' {}",
                indent(depth),
                label,
                to_string(e.op),
                position(expr.location)
            );
            dump_expr(out, *e.lhs, depth + 1, "lhs: ");
            dump_expr(out, *e.rhs, depth + 1, "rhs: ");
          },
      },
      expr.kind
  );
}

void dump_stmt(std::FILE *out, const Stmt &stmt, int depth) {
  std::visit(
      overloaded{
          [&](const ExprStmt &s) {
            std::println(out, "{}ExprStmt {}", indent(depth), position(stmt.location));
            dump_expr(out, s.expr, depth + 1, "");
          },
      },
      stmt.kind
  );
}

void dump_fn(std::FILE *out, const FnDecl &fn, int depth) {
  std::println(out, "{}FnDecl '{}' {}", indent(depth), fn.name, position(fn.location));
  for (const FnParam &param : fn.params) {
    std::println(
        out,
        "{}param: '{}' type '{}' {}",
        indent(depth + 1),
        param.name,
        param.type.name,
        position(param.location)
    );
  }
  if (fn.return_type) {
    std::println(out, "{}returns: type '{}'", indent(depth + 1), fn.return_type->name);
  }
  for (const Stmt &stmt : fn.body) {
    dump_stmt(out, stmt, depth + 1);
  }
}

} // namespace

void dump_tokens(std::FILE *out, const std::vector<Token> &tokens) {
  for (const Token &token : tokens) {
    std::println(
        out, "{:<7} {:<10} '{}'", position(token.location), kind_name(token.kind), token.text
    );
  }
}

void dump_module(std::FILE *out, const Module &module) {
  std::println(out, "Module");
  for (const FnDecl &fn : module.fns) {
    dump_fn(out, fn, 1);
  }
}

} // namespace nexus::driver
