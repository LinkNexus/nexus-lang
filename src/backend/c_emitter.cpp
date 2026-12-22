#include "backend/c_emitter.hpp"
#include "frontend/ast.hpp"
#include "frontend/diagnostics.hpp"
#include "helpers.hpp"
#include <algorithm>
#include <cassert>
#include <charconv>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <variant>

namespace {
constexpr std::string_view headersPrelude = R"C(#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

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
void CEmitter::make_diagnostic(
    const Location &location, const std::string_view message, DiagnosticLevel level
) {
  diagnostics_.push_back({
      .level = level,
      .location = location,
      .message = std::string{message},
  });
}

void CEmitter::write_indent(std::size_t indentLevel) {
  for (std::size_t i = 0; i < indentLevel * indent_spaces_; ++i) {
    output_ += " ";
  }
}

CEmitter::CEmitter(const Module &module, std::string sourceName, std::size_t indentSpaces)
    : module_{module},
      source_name_{std::move(sourceName)},
      indent_spaces_{indentSpaces} {}

void CEmitter::collect_functions() {
  for (const auto &fn : module_.functions) {
    if (fn.name == "print") {
      make_diagnostic(fn.location, "function 'print' is reserved and cannot be redefined");
      continue;
    }

    if (functions_.contains(fn.name)) {
      make_diagnostic(fn.location, std::format("function '{}' is already defined", fn.name));
      continue;
    }

    std::string cName = std::format("nx_{}", fn.name);

    functions_.insert({
        fn.name,
        FunctionInfo{.decl = &fn, .c_name = std::move(cName)},
    });
  }

  if (!functions_.contains("main")) {
    make_diagnostic(Location{}, "function 'main' is required but was not found");
    return;
  }

  const auto &mainFn = functions_.at("main").decl;

  if (!mainFn->params.empty()) {
    make_diagnostic(mainFn->location, "function 'main' can not have parameters");
  }
}

void CEmitter::validate_module() {
  for (const auto &fn : module_.functions) {
    validate_function(fn);
  }
}

void CEmitter::validate_function(const FnDecl &fn) {
  for (const auto &param : fn.params) {
    if (param.type.name != "i32") {
      make_diagnostic(
          param.location,
          std::format("parameter '{}' has unsupported type '{}'", param.name, param.type.name)
      );
    }
  }

  if (fn.name == "main" && fn.return_type) {
    make_diagnostic(fn.location, "function 'main' cannot have a return type yet");
  }

  for (const auto &stmt : fn.body) {
    validate_stmt(stmt);
  }
}

void CEmitter::validate_stmt(const Stmt &stmt) {
  std::visit(
      overloaded{
          [this](const ExprStmt &kind) { validate_expr(kind.expr); },
      },
      stmt.kind
  );
}

void CEmitter::validate_expr(const Expr &expr) {
  std::visit(
      overloaded{
          [this, &expr](const IntExpr &kind) { validate_integer(expr, kind); },
          [this](const CallExpr &kind) { validate_call(kind); },
          [this](const UnaryExpr &kind) { validate_expr(*kind.operand); },
          [this](const BinaryExpr &kind) {
            validate_expr(*kind.lhs);
            validate_expr(*kind.rhs);
          },
          [this, &expr](const IdentExpr &kind) {
            make_diagnostic(
                expr.location,
                std::format("function name '{}' cannot be used as an expression", kind.name)
            );
          },
      },
      expr.kind
  );
}

void CEmitter::validate_integer(const Expr &expr, const IntExpr &kind) {
  std::int32_t value{};

  const auto first = kind.text.data();
  const auto last = first + kind.text.size();

  const auto [ptr, ec] = std::from_chars(first, last, value);

  if (ec == std::errc::result_out_of_range) {
    make_diagnostic(expr.location, "integer literal does not fit in type 'i32'");
    return;
  }

  assert(ec == std::errc{} && ptr == last);

  integer_values_.insert({expr.id, std::to_string(value)});
}

void CEmitter::validate_call(const CallExpr &call) {
  const auto *identifier = std::get_if<IdentExpr>(&call.callee->kind);

  if (!identifier) {
    make_diagnostic(
        call.callee->location, "expected an identifier as the callee in a function call"
    );
    return;
  }

  const auto &calleeName = identifier->name;

  if (calleeName == "print") {
    if (call.args.size() != 1) {
      make_diagnostic(
          call.callee->location,
          std::format("function 'print' expects 1 argument but got {}", call.args.size())
      );
    }

    for (const Expr &arg : call.args) {
      validate_expr(arg);
    }

    return;
  }

  const auto it = functions_.find(calleeName);

  if (it == functions_.end()) {
    make_diagnostic(call.callee->location, std::format("function '{}' is not defined", calleeName));
    return;
  }

  const auto &calleeFn = it->second.decl;

  if (call.args.size() != calleeFn->params.size()) {
    make_diagnostic(
        call.callee->location,
        std::format(
            "function '{}' expects {} arguments but got {}",
            calleeName,
            calleeFn->params.size(),
            call.args.size()
        )
    );
  }

  for (const Expr &arg : call.args) {
    validate_expr(arg);
  }
}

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

std::string_view CEmitter::return_type(const FnDecl &fn) {
  if (!fn.return_type) {
    return "void";
  }

  return "int32_t";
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
    write("int32_t nx_arg_{}", i);
  }
}

void CEmitter::emit_signature(const FnDecl &fn) {
  const auto &fnInfo = functions_.at(fn.name);
  write("static {} {}(", return_type(fn), fnInfo.c_name);
  emit_parameters(fn);
  write(")");
}

void CEmitter::emit_prototypes() {
  for (const auto &fn : module_.functions) {
    emit_signature(fn);
    write(";\n");
  }

  write("\n");
}

void CEmitter::emit_functions_impl() {
  for (const auto &fn : module_.functions) {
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
  write("{}", unary_spelling(expr.op));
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
    write("{}", binary_spelling(expr.op));
    emit_expr(*expr.rhs);
  }

  write(")");
}

void CEmitter::emit_expr(const Expr &expr) {
  std::visit(
      overloaded{
          [this, &expr](const IntExpr &) { emit_integer(expr); },
          [this](const CallExpr &kind) { emit_call(kind); },
          [](const IdentExpr &) { std::unreachable(); },
          [this](const UnaryExpr &kind) { emit_unary(kind); },
          [this](const BinaryExpr &kind) { emit_binary_expr(kind); },
      },
      expr.kind
  );
}

void CEmitter::emit_integer(const Expr &expr) {
  write("{}", integer_values_.at(expr.id));
}

void CEmitter::emit_call(const CallExpr &expr) {
  const auto &identifier = std::get<IdentExpr>(expr.callee->kind);

  if (identifier.name == "print") {
    write("nxrt_print_i32");
  } else {
    const auto &fnInfo = functions_.at(identifier.name);
    write("{}", fnInfo.c_name);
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
  const auto &mainFnInfo = functions_.at("main");

  output_ += "int main(void) {\n";

  if (mainFnInfo.decl->return_type) {
    write_indent(1);
    write("return {}();\n", mainFnInfo.c_name);
  } else {
    write_indent(1);
    write("{}();\n", mainFnInfo.c_name);
    write_indent(1);
    write("return 0;\n");
  }

  output_ += "}\n";
}

std::expected<std::string, std::vector<Diagnostic>> CEmitter::emit() {
  collect_functions();
  validate_module();

  auto errDiagnosticsCount =
      std::count_if(diagnostics_.begin(), diagnostics_.end(), [](const Diagnostic &d) {
        return d.level == DiagnosticLevel::Error;
      });

  if (errDiagnosticsCount > 0) {
    return std::unexpected(std::move(diagnostics_));
  }

  emit_prelude();
  emit_prototypes();
  emit_functions_impl();
  emit_main_fn();

  return std::move(output_);
}

} // namespace nexus
