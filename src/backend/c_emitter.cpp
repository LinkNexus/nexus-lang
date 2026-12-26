#include "backend/c_emitter.hpp"
#include "frontend/ast.hpp"
#include "helpers.hpp"
#include <cassert>
#include <format>
#include <string>
#include <string_view>
#include <variant>

namespace {
constexpr std::string_view headersPrelude = R"C(#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

)C";

constexpr std::string_view runtimePrelude = R"C(
_Noreturn static void nxrt_panic(
    int col,
    int row,
    const char *message
) {
    fprintf(
        stderr,
        "%s:%d:%d: runtime error: %s\n",
        nxrt_file,
        row,
        col,
        message
    );

    exit(1);
}

static void nxrt_print_i32(int32_t value) {
    printf("%" PRId32 "\n", value);
}

static void nxrt_print_boolean(bool value) {
    printf("%s\n", value ? "true" : "false");
}

static int32_t nxrt_divide_i32(int32_t a, int32_t b, int32_t col, int32_t row) {
    if (b == 0)
        nxrt_panic(col, row, "division by zero");

    if (a == INT32_MIN && b == -1)
        return INT32_MIN;

    return a / b;
}

static int32_t nxrt_rem_i32(int32_t a, int32_t b, int32_t col, int32_t row) {
    if (b == 0)
      nxrt_panic(col, row, "remainder by zero");

    if (a == INT32_MIN && b == -1)
      return 0;

    return a % b;
}

)C";
} // namespace

namespace nexus {
void CEmitter::write_indent(std::size_t indentLevel) {
  for (std::size_t i = 0; i < indentLevel * indent_spaces_; ++i) {
    output_ += " ";
  }
}

CEmitter::CEmitter(
    const Module &module,
    const SemanticAnalyzer::Info &info,
    std::string sourceName,
    std::size_t indentSpaces
)
    : module_{&module},
      semantic_info_{&info},
      source_name_{sourceName},
      indent_spaces_{indentSpaces} {}

void CEmitter::emit_c_string_literal(const std::string_view str) {
  write("\"");

  for (unsigned char c : str) {
    switch (c) {
    case '\r':
      write("\\r");
      break;

    case '\n':
      write("\\n");
      break;

    case '\t':
      write("\\t");
      break;

    case '\\':
      write("\\\\");
      break;

    case '"':
      write("\\\"");
      break;

    case '?':
      write("\\?");
      break;

    default:
      if (c >= 0x20 && c <= 0x7E) {
        write("{}", static_cast<char>(c));
      } else {
        // Exactly three octal digits: avoids consuming
        // subsequent characters as part of the escape.
        write("\\{:03o}", static_cast<unsigned>(c));
      }
      break;
    }
  }

  write("\"");
}

void CEmitter::emit_prelude() {
  write("{}", headersPrelude);

  write("static const char nxrt_file[] = ");
  emit_c_string_literal(source_name_);
  output_ += ";\n\n";

  write("{}", runtimePrelude);
}

void CEmitter::emit_parameters(const FnDecl &fn) {
  if (fn.params.empty()) {
    write("void");
    return;
  }

  for (std::size_t i = 0; i < fn.params.size(); ++i) {
    if (i != 0) {
      write(", ");
    }

    // Parameter names are compiler-generated too. There is
    // no local variable references yet.
    auto argType = semantic_info_->node_types_.at(fn.params[i].id);
    write("{} nx_arg_{}", c_type(argType), i);
  }
}

std::string_view CEmitter::c_type(ExprType type) {

  switch (type) {
  case ExprType::I32:
    return "int32_t";
  case ExprType::Bool:
    return "bool";
  case ExprType::Void:
    return "void";
  default:
    std::unreachable();
  }
}

void CEmitter::emit_signature(const FnDecl &fn) {
  auto type = semantic_info_->node_types_.at(fn.id);
  write("static {} {}(", c_type(type), fn_c_names_.at(&fn));
  emit_parameters(fn);
  write(")");
}

void CEmitter::emit_prototypes() {
  for (const auto &fn : module_->fns) {
    emit_signature(fn);
    write(";\n");
  }

  write("\n");
}

void CEmitter::emit_functions_impl() {
  for (const auto &fn : module_->fns) {
    emit_function_impl(fn);
    write("\n");
  }
}

void CEmitter::emit_function_impl(const FnDecl &fn) {
  std::size_t indentLevel = 1;

  emit_signature(fn);
  output_ += " {\n";

  for (const auto &stmt : fn.body) {
    emit_stmt(stmt, indentLevel);
  }

  output_ += "}\n";
}

void CEmitter::emit_stmt(const Stmt &stmt, std::size_t indentLevel) {
  std::visit(
      overloaded{
          [this, &indentLevel](const ExprStmt &kind) {
            write_indent(indentLevel);
            emit_expr(kind.expr);
            write(";\n");
          },
      },
      stmt.kind
  );
}

void CEmitter::emit_unary(const UnaryExpr &expr) {
  write("(");
  write("{}", to_string(expr.op));
  emit_expr(*expr.operand);
  write(")");
}

void CEmitter::emit_binary_expr(const BinaryExpr &expr) {
  write("(");

  if (expr.op == BinaryOp::Divide || expr.op == BinaryOp::Modulo) {
    write("nxrt_{}_i32(", (expr.op == BinaryOp::Divide) ? "divide" : "rem");
    emit_expr(*expr.lhs);
    write(", ");
    emit_expr(*expr.rhs);
    write(", {}, {})", expr.op_location.column, expr.op_location.line);
  } else {
    emit_expr(*expr.lhs);
    write("{}", to_string(expr.op));
    emit_expr(*expr.rhs);
  }

  write(")");
}

void CEmitter::emit_bool(const BoolExpr &expr) {
  write("{}", expr.value ? "true" : "false");
}

void CEmitter::emit_expr(const Expr &expr) {
  std::visit(
      overloaded{
          [this, &expr](const IntExpr &) { emit_integer(expr); },
          [this](const CallExpr &kind) { emit_call(kind); },
          [](const IdentExpr &) { std::unreachable(); },
          [this](const UnaryExpr &kind) { emit_unary(kind); },
          [this](const BinaryExpr &kind) { emit_binary_expr(kind); },
          [this](const BoolExpr &kind) { emit_bool(kind); }
      },
      expr.kind
  );
}

void CEmitter::emit_integer(const Expr &expr) {
  write("{}", semantic_info_->integer_values.at(expr.id));
}

void CEmitter::emit_call(const CallExpr &expr) {
  const auto &identifier = std::get<IdentExpr>(expr.callee->kind);

  if (identifier.name == "print") {
    auto cFnName = semantic_info_->node_types_.at(expr.args[0].id) == ExprType::Bool
                       ? "nxrt_print_boolean"
                       : "nxrt_print_i32";
    write("{}", cFnName);
  } else {
    const auto &fn = semantic_info_->fns.at(identifier.name);
    write("{}", fn_c_names_.at(fn));
  }

  write("(");

  for (std::size_t i = 0; i < expr.args.size(); ++i) {
    if (i != 0) {
      write(", ");
    }

    emit_expr(expr.args[i]);
  }

  write(")");
}

void CEmitter::emit_main_fn() {
  const auto &mainFn = semantic_info_->fns.at("main");
  auto mainFnType = semantic_info_->node_types_.at(mainFn->id);
  const auto &mainFnCName = fn_c_names_.at(mainFn);

  output_ += "int main(void) {\n";

  if (mainFn->return_type && mainFnType == ExprType::I32) {
    write_indent(1);
    write("return {}();\n", mainFnCName);
  } else {
    write_indent(1);
    write("{}();\n", mainFnCName);
    write_indent(1);
    write("return 0;\n");
  }

  output_ += "}\n";
}

void CEmitter::collect_functions() {
  for (const auto &fn : module_->fns) {
    const auto cName = std::format("nx_{}", fn.name);
    fn_c_names_.insert({&fn, cName});
  }
}

std::string CEmitter::emit() {
  emit_prelude();

  collect_functions();
  emit_prototypes();

  emit_functions_impl();
  emit_main_fn();

  return std::move(output_);
}

} // namespace nexus
