#pragma once

#include "frontend/token.hpp"
#include <algorithm>
#include <cassert>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace nexus {
using NodeId = std::uint32_t;

struct Node {
  Location location{};
  NodeId id{};
};

enum class UnaryOp { Plus, Minus, Not };

inline std::string_view to_string(UnaryOp op) {
  switch (op) {
  case UnaryOp::Plus:
    return "+";
  case UnaryOp::Minus:
    return "-";
  case UnaryOp::Not:
    return "!";
  }

  std::unreachable();
}

enum class BinaryOp { Plus, Minus, Multiply, Divide, Modulo };

inline std::string_view to_string(BinaryOp op) {
  switch (op) {
  case BinaryOp::Plus:
    return "+";
  case BinaryOp::Minus:
    return "-";
  case BinaryOp::Multiply:
    return "*";
  case BinaryOp::Divide:
    return "/";
  case BinaryOp::Modulo:
    return "%";
  }

  std::unreachable();
}

struct Expr;

// We store the number text as it is for a reason.
// If the given literal is far too big for the given type or for any of the available integer types
// if no type is specified, we will report an error later on in the semantic analysis phase.
struct IntExpr {
  std::string text{};
};

struct BoolExpr {
  bool value{};
};

struct CallExpr {
  std::unique_ptr<Expr> callee;
  std::vector<Expr> args;
};

struct TypeExpr {
  std::string name{};
};

struct IdentExpr {
  std::string name{};
};

struct UnaryExpr {
  UnaryOp op{};
  std::unique_ptr<Expr> operand{};
};

struct BinaryExpr {
  BinaryOp op{};
  Location op_location{};
  std::unique_ptr<Expr> lhs{}, rhs{};
};

struct Expr : Node {
  std::variant<IntExpr, CallExpr, IdentExpr, UnaryExpr, BinaryExpr, BoolExpr> kind;
};

struct ExprStmt {
  Expr expr{};
};

struct Stmt : Node {
  std::variant<ExprStmt> kind;
};

struct FnParam : Node {
  std::string name{};
  TypeExpr type{};
};

struct FnDecl : Node {
  std::string name{};
  std::optional<TypeExpr> return_type{};
  std::vector<FnParam> params{};
  std::vector<Stmt> body{};
};

struct Module {
  std::vector<FnDecl> fns{};
};
} // namespace nexus
