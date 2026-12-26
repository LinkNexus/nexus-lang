#pragma once

#include "frontend/ast.hpp"
#include "frontend/diagnostics.hpp"
#include <cstdint>
#include <expected>
#include <unordered_map>
#include <vector>

namespace nexus {
enum class ExprType { I32, Bool, Void, Error };

class SemanticAnalyzer {
private:
  const Module *module_;
  std::vector<Diagnostic> diagnostics_{};
  std::unordered_map<NodeId, std::int32_t> integer_values_{};
  std::unordered_map<NodeId, ExprType> node_types_{};
  std::unordered_map<std::string, const FnDecl *> fns_{};

private:
  void make_diagnostic(
      const Location &location,
      const std::string_view message,
      DiagnosticLevel level = DiagnosticLevel::Error
  );

  void collect_fns();
  void validate_module();
  ExprType resolve_type_name(const std::string_view typeName);
  void validate_function(const FnDecl &fn);
  void validate_stmt(const Stmt &stmt);
  ExprType validate_expr(const Expr &expr);
  ExprType validate_integer(const Expr &expr, const IntExpr &kind);
  ExprType validate_call(const CallExpr &call);

public:
  struct Info {
    std::unordered_map<std::string, const FnDecl *> fns{};
    std::unordered_map<NodeId, std::int32_t> integer_values{};
    std::unordered_map<NodeId, ExprType> node_types_{};
  };

public:
  SemanticAnalyzer(const Module &module);
  std::expected<Info, std::vector<Diagnostic>> check();
};

} // namespace nexus
