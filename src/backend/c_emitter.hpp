#pragma once

#include "frontend/ast.hpp"
#include "frontend/diagnostics.hpp"
#include <expected>
#include <format>
#include <unordered_map>
#include <vector>

namespace nexus {
struct FunctionInfo {
  const FnDecl *decl{nullptr};
  std::string c_name{};
};

class CEmitter {
private:
  const Module &module_;
  std::string source_name_{};
  std::vector<Diagnostic> diagnostics_{};
  std::string output_{};
  std::size_t indent_spaces_{};
  std::unordered_map<std::string, FunctionInfo> functions_{};
  std::unordered_map<std::uint32_t, std::string> integer_values_{};

private:
  void make_diagnostic(
      const Location &location,
      const std::string_view message,
      DiagnosticLevel level = DiagnosticLevel::Error
  );
  void write_indent(std::size_t indent);
  void collect_functions();
  void validate_module();
  void validate_function(const FnDecl &fn);
  void validate_stmt(const Stmt &stmt);
  void validate_expr(const Expr &expr);
  void validate_integer(const Expr &expr, const IntExpr &kind);
  void validate_call(const CallExpr &call);

  void emit_c_string_literal(const std::string_view str);
  void emit_prelude();
  std::string_view return_type(const FnDecl &fn);
  void emit_parameters(const FnDecl &fn);
  void emit_signature(const FnDecl &fn);
  void emit_prototypes();
  void emit_functions_impl();
  void emit_function_impl(const FnDecl &fn);
  void emit_stmt(const Stmt &stmt, std::size_t indentLevel);
  void emit_unary(const UnaryExpr &expr);
  void emit_binary_expr(const BinaryExpr &expr);
  void emit_expr(const Expr &expr);
  void emit_integer(const Expr &expr);
  void emit_call(const CallExpr &expr);
  void emit_main_fn();

  template <typename... Args>
  void write(std::format_string<Args...> fmt, Args &&...args) {
    std::format_to(std::back_inserter(output_), fmt, std::forward<Args>(args)...);
  }

public:
  CEmitter(const Module &module, std::string sourceName, std::size_t indentSpaces = 4);
  std::expected<std::string, std::vector<Diagnostic>> emit();
};
} // namespace nexus
