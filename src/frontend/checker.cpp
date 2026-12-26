#include "frontend/checker.hpp"
#include "helpers.hpp"
#include <algorithm>
#include <cassert>
#include <charconv>
#include <format>

namespace {
inline std::string_view to_string(nexus::ExprType type) {
  switch (type) {
  case nexus::ExprType::I32:
    return "i32";
  case nexus::ExprType::Bool:
    return "bool";
  case nexus::ExprType::Void:
    return "void";
  case nexus::ExprType::Error:
    return "error";
  }

  std::unreachable();
}
} // namespace

namespace nexus {

void SemanticAnalyzer::make_diagnostic(
    const Location &location, const std::string_view message, DiagnosticLevel level
) {
  diagnostics_.push_back({
      .level = level,
      .location = location,
      .message = std::string{message},
  });
}

void SemanticAnalyzer::collect_fns() {
  for (const auto &fn : module_->fns) {
    if (fn.name == "print") {
      make_diagnostic(fn.location, "function 'print' is reserved and cannot be redefined");
      continue;
    }

    if (fns_.contains(fn.name)) {
      make_diagnostic(fn.location, std::format("function '{}' is already defined", fn.name));
      continue;
    }

    fns_.insert({
        fn.name,
        &fn,
    });
  }

  if (!fns_.contains("main")) {
    make_diagnostic(Location{}, "function 'main' is required but was not found");
    return;
  }

  const auto &mainFn = fns_.at("main");

  if (!mainFn->params.empty()) {
    make_diagnostic(mainFn->location, "function 'main' can not have parameters");
  }
}

void SemanticAnalyzer::validate_module() {
  for (const auto &fn : module_->fns)
    validate_function(fn);
}

ExprType SemanticAnalyzer::resolve_type_name(const std::string_view typeName) {
  if (typeName == "i32") {
    return ExprType::I32;
  }

  if (typeName == "bool") {
    return ExprType::Bool;
  }

  if (typeName == "void") {
    return ExprType::Void;
  }

  return ExprType::Error;
}

void SemanticAnalyzer::validate_function(const FnDecl &fn) {
  for (const auto &param : fn.params) {
    auto type = resolve_type_name(param.type.name);

    if (type == ExprType::Error) {
      make_diagnostic(
          param.location,
          std::format("parameter '{}' has unsupported type '{}'", param.name, param.type.name)
      );
    } else
      node_types_.insert({param.id, type});
  }

  if (fn.return_type) {
    if (fn.name == "main" && (fn.return_type->name != "void" && fn.return_type->name != "i32")) {
      make_diagnostic(
          fn.location,
          std::format(
              "function 'main' can only have return type 'void' or 'i32' but got '{}'",
              std::string(fn.return_type->name)
          )
      );
    } else {
      auto type = resolve_type_name(fn.return_type->name);

      if (type == ExprType::Error) {
        make_diagnostic(
            fn.location,
            std::format(
                "function '{}' has unsupported return type '{}'", fn.name, fn.return_type->name
            )
        );
      } else
        node_types_.insert({fn.id, type});
    }
  } else
    node_types_.insert({fn.id, ExprType::Void});

  for (const auto &stmt : fn.body) {
    validate_stmt(stmt);
  }
}

void SemanticAnalyzer::validate_stmt(const Stmt &stmt) {
  std::visit(
      overloaded{
          [this](const ExprStmt &kind) { validate_expr(kind.expr); },
      },
      stmt.kind
  );
}

ExprType SemanticAnalyzer::validate_expr(const Expr &expr) {
  auto type = std::visit(
      overloaded{
          [this, &expr](const IntExpr &kind) { return validate_integer(expr, kind); },
          [](const BoolExpr &) { return ExprType::Bool; },
          [this](const CallExpr &kind) { return validate_call(kind); },
          [this](const UnaryExpr &kind) {
            auto type = validate_expr(*kind.operand);

            if (type == ExprType::Error) {
              return ExprType::Error;
            }

            if (kind.op == UnaryOp::Not && type != ExprType::Bool) {
              make_diagnostic(
                  kind.operand->location,
                  std::format(
                      "unary operator '{}' cannot be applied to operand of type '{}'",
                      to_string(kind.op),
                      ::to_string(type)
                  )
              );

              return ExprType::Error;
            }

            if ((kind.op == UnaryOp::Minus || kind.op == UnaryOp::Plus) && type != ExprType::I32) {
              make_diagnostic(
                  kind.operand->location,
                  std::format(
                      "unary operator '{}' cannot be applied to operand of type '{}'",
                      to_string(kind.op),
                      ::to_string(type)
                  )
              );

              return ExprType::Error;
            }

            return type;
          },
          [this](const BinaryExpr &kind) {
            auto lhsType = validate_expr(*kind.lhs);
            auto rhsType = validate_expr(*kind.rhs);

            if (lhsType == ExprType::Error || rhsType == ExprType::Error) {
              return ExprType::Error;
            }

            if (lhsType != rhsType || lhsType != ExprType::I32) {
              make_diagnostic(
                  kind.op_location,
                  std::format(
                      "binary operator '{}' cannot be applied to operands of type '{}' and '{}'",
                      to_string(kind.op),
                      ::to_string(lhsType),
                      ::to_string(rhsType)
                  )
              );

              return ExprType::Error;
            }

            return lhsType;
          },
          [this, &expr](const IdentExpr &kind) {
            make_diagnostic(
                expr.location,
                std::format("function name '{}' cannot be used as an expression", kind.name)
            );

            return ExprType::Error;
          },
      },
      expr.kind
  );

  if (type != ExprType::Error) {
    node_types_.insert({expr.id, type});
  }

  return type;
}

ExprType SemanticAnalyzer::validate_integer(const Expr &expr, const IntExpr &kind) {
  std::int32_t value{};

  const auto first = kind.text.data();
  const auto last = first + kind.text.size();

  const auto [ptr, ec] = std::from_chars(first, last, value);

  if (ec == std::errc::result_out_of_range) {
    make_diagnostic(expr.location, "integer literal does not fit in type 'i32'");
    return ExprType::Error;
  }

  assert(ec == std::errc{} && ptr == last);

  integer_values_.insert({expr.id, value});
  return ExprType::I32;
}

ExprType SemanticAnalyzer::validate_call(const CallExpr &call) {
  const auto *identifier = std::get_if<IdentExpr>(&call.callee->kind);

  if (!identifier) {
    make_diagnostic(
        call.callee->location, "expected an identifier as the callee in a function call"
    );
    return ExprType::Error;
  }

  const auto &calleeName = identifier->name;

  if (calleeName == "print") {
    if (call.args.size() != 1) {
      make_diagnostic(
          call.callee->location,
          std::format("function 'print' expects 1 argument but got {}", call.args.size())
      );

      return ExprType::Error;
    }

    for (const Expr &arg : call.args) {
      auto argType = validate_expr(arg);

      if (argType != ExprType::Error && argType != ExprType::I32 && argType != ExprType::Bool) {
        make_diagnostic(
            arg.location,
            std::format(
                "function 'print' expects an argument of type 'i32' or 'bool' but got '{}'",
                ::to_string(argType)
            )
        );
      }
    }

    return ExprType::Void;
  }

  const auto it = fns_.find(calleeName);

  if (it == fns_.end()) {
    make_diagnostic(call.callee->location, std::format("function '{}' is not defined", calleeName));
    return ExprType::Error;
  }

  const auto &calleeFn = it->second;
  bool hasError = false;

  for (std::size_t i = 0; i < std::max(call.args.size(), calleeFn->params.size()); ++i) {
    if (i >= call.args.size()) {
      make_diagnostic(
          call.callee->location,
          std::format(
              "missing argument {} of type '{}' for function '{}'",
              i + 1,
              calleeFn->params[i].type.name,
              calleeName
          )
      );
      hasError = true;
      break;
    }

    if (i >= calleeFn->params.size()) {
      auto argType = validate_expr(call.args[i]);

      if (argType != ExprType::Error) {
        make_diagnostic(
            call.args[i].location,
            std::format(
                "unexpected argument {} of type '{}' for function '{}'",
                i + 1,
                ::to_string(node_types_.at(call.args[i].id)),
                calleeName
            )
        );
      }

      hasError = true;
      break;
    }

    const auto &arg = call.args[i];
    const auto &param = calleeFn->params[i];

    auto argType = validate_expr(arg);
    auto paramType = resolve_type_name(param.type.name);

    if (argType == ExprType::Error || paramType == ExprType::Error) {
      hasError = true;
      continue;
    }

    if (argType != paramType) {
      make_diagnostic(
          arg.location,
          std::format(
              "argument {} of function '{}' expects type '{}' but got '{}'",
              i + 1,
              calleeName,
              ::to_string(paramType),
              ::to_string(argType)
          )
      );

      hasError = true;
    }
  }

  return hasError ? ExprType::Error
                  : resolve_type_name(calleeFn->return_type ? calleeFn->return_type->name : "void");
}

SemanticAnalyzer::SemanticAnalyzer(const Module &module) : module_{&module} {}

std::expected<SemanticAnalyzer::Info, std::vector<Diagnostic>> SemanticAnalyzer::check() {
  collect_fns();
  validate_module();

  auto errCount = std::count_if(diagnostics_.begin(), diagnostics_.end(), [](const Diagnostic &d) {
    return d.level == DiagnosticLevel::Error;
  });

  return errCount > 0 ? std::unexpected(std::move(diagnostics_))
                      : std::expected<Info, std::vector<Diagnostic>>{Info{
                            .fns = std::move(fns_),
                            .integer_values = std::move(integer_values_),
                            .node_types_ = std::move(node_types_),
                        }};
}
} // namespace nexus
