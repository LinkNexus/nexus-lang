#pragma once

// Human-readable dumps of frontend data, for `nexus lex` / `nexus parse` and
// the tests in tests/lex/ and tests/parse/. Debug output only: the format can
// change whenever it is useful, as long as the expected test files change too.

#include "frontend/ast.hpp"
#include "frontend/token.hpp"

#include <cstdio>
#include <vector>

namespace nexus::driver {

// One token per line:  <line>:<col> <Kind> '<text>'
void dump_tokens(std::FILE *out, const std::vector<Token> &tokens);

// One node per line, children indented by two spaces. Locations are printed,
// node ids are not (they are an implementation detail and would make every
// expected output change whenever the parser numbers nodes differently).
void dump_module(std::FILE *out, const Module &module);

} // namespace nexus::driver
