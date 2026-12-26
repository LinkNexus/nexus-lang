#pragma once

#include "frontend/ast.hpp"
#include "frontend/checker.hpp"
#include "frontend/diagnostics.hpp"
#include <format>
#include <vector>

namespace nexus {
class CEmitter {
private:
  const Module *module_;
  const SemanticAnalyzer::Info *semantic_info_;
  std::unordered_map<const FnDecl *, std::string> fn_c_names_{};
  std::string source_name_{};
  std::string output_{};
  std::size_t indent_spaces_{};

private:
  void write_indent(std::size_t indent);

  void emit_c_string_literal(const std::string_view str);
  void emit_prelude();
  void emit_parameters(const FnDecl &fn);
  std::string_view c_type(ExprType type);
  void emit_signature(const FnDecl &fn);
  void emit_prototypes();
  void emit_functions_impl();
  void emit_function_impl(const FnDecl &fn);
  void emit_stmt(const Stmt &stmt, std::size_t indentLevel);
  void emit_unary(const UnaryExpr &expr);
  void emit_binary_expr(const BinaryExpr &expr);
  void emit_bool(const BoolExpr &expr);
  void emit_expr(const Expr &expr);
  void emit_integer(const Expr &expr);
  void emit_call(const CallExpr &expr);
  void emit_main_fn();
  void collect_functions();

  template <typename... Args>
  void write(std::format_string<Args...> fmt, Args &&...args) {
    std::format_to(std::back_inserter(output_), fmt, std::forward<Args>(args)...);
  }

public:
  CEmitter(
      const Module &module,
      const SemanticAnalyzer::Info &info,
      std::string sourceName,
      std::size_t indentSpaces = 4
  );
  std::string emit();
};
} // namespace nexus
