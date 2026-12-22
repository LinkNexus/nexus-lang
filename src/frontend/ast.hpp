#pragma once

#include "frontend/token.hpp"
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace nexus {
struct Node {
  Location location{};
  std::uint32_t id{};
};

struct Expr;

// We store the number text as it is for a reason.
// If the given literal is far too big for the given type or for any of the available integer types
// if no type is specified, we will report an error later on in the semantic analysis phase.
struct IntExpr {
  std::string text{};
};

struct CallExpr {
  std::unique_ptr<Expr> callee{};
  std::vector<Expr> args{};
};

struct TypeExpr {
  std::string name{};
};

struct IdentExpr {
  std::string name{};
};

struct Expr : Node {
  std::variant<IntExpr, CallExpr, IdentExpr> kind;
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
  std::vector<FnDecl> functions{};
};
} // namespace nexus
