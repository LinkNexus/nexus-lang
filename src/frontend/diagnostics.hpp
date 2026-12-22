#pragma once

#include "frontend/token.hpp"
#include <string>

namespace nexus {
enum class DiagnosticLevel { Error, Warning, Info };

struct Diagnostic {
  DiagnosticLevel level{DiagnosticLevel::Error};
  Location location{};
  std::string message{};
};
} // namespace nexus
