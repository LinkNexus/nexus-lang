// nexus command-line driver.
//
//   nexus build <file.nx> [-o <out>] [--tcc] [-O]   compile a program
//   nexus cc    <file.c>  [-o <out>] [--tcc] [-O]   compile C with the backend's flags
//   nexus lex   <file.nx>                           print the token stream
//   nexus parse <file.nx>                           print the syntax tree
//   nexus emit  <file.nx>                           print the generated C
//   nexus --version
//
// `cc` exists so the backend invocation can be tested before the frontend
// exists, and later for poking at hand-edited generated C. `lex`, `parse` and
// `emit` show what one stage produced; tests/lex/, tests/parse/ and
// tests/emit/ use them.

#include "backend/c_emitter.hpp"
#include "driver/c_compiler.hpp"
#include "driver/dump.hpp"
#include "frontend/diagnostics.hpp"
#include "frontend/lexer.hpp"
#include "frontend/parser.hpp"

#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <print>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace nexus::driver;

namespace {

constexpr std::string_view usage = R"(usage:
  nexus build <file.nx> [-o <out>] [--tcc] [-O]
  nexus cc    <file.c>  [-o <out>] [--tcc] [-O]
  nexus lex   <file.nx>
  nexus parse <file.nx>
  nexus emit  <file.nx>
  nexus --version
)";

struct Args {
    std::string command;
    fs::path input;
    std::optional<fs::path> output;
    CCompileOptions cc;
};

std::optional<Args> parse_args(std::span<char *const> argv) {
    if (argv.size() < 2) {
        return std::nullopt;
    }
    Args args;
    args.command = argv[1];
    for (std::size_t i = 2; i < argv.size(); ++i) {
        std::string_view arg = argv[i];
        if (arg == "-o") {
            if (++i == argv.size()) {
                std::println(stderr, "error: -o needs a path");
                return std::nullopt;
            }
            args.output = argv[i];
        } else if (arg == "--tcc") {
            args.cc.backend = Backend::Tcc;
        } else if (arg == "-O") {
            args.cc.optimize = true;
        } else if (arg.starts_with('-')) {
            std::println(stderr, "error: unknown option '{}'", arg);
            return std::nullopt;
        } else if (args.input.empty()) {
            args.input = arg;
        } else {
            std::println(stderr, "error: more than one input file");
            return std::nullopt;
        }
    }
    if (args.input.empty()) {
        std::println(stderr, "error: no input file");
        return std::nullopt;
    }
    return args;
}

std::optional<std::string> read_file(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream buf;
    buf << in.rdbuf();
    return std::move(buf).str();
}

// Default output: the input's stem next to the current directory,
// so `nexus build hello.nx` produces ./hello.
fs::path output_path(const Args &args) {
    return args.output.value_or(args.input.stem());
}

int run_cc(const Args &args) {
    auto result = compile_c(args.input, output_path(args), args.cc);
    if (!result) {
        std::println(stderr, "error: {}", result.error());
        return 1;
    }
    return 0;
}

std::string_view level_name(nexus::DiagnosticLevel level) {
    switch (level) {
    case nexus::DiagnosticLevel::Error:   return "error";
    case nexus::DiagnosticLevel::Warning: return "warning";
    case nexus::DiagnosticLevel::Info:    return "note";
    }
    std::unreachable();
}

// file:line:col: error: message. The driver adds the file name: diagnostics
// carry only a Location, and only the driver knows which file was read.
void report(const fs::path &file, const nexus::Diagnostic &diagnostic) {
    std::println(
        stderr,
        "{}:{}:{}: {}: {}",
        file.string(),
        diagnostic.location.line,
        diagnostic.location.column,
        level_name(diagnostic.level),
        diagnostic.message
    );
}

// Prints every diagnostic; true if any of them is an error.
bool report_all(const fs::path &file, const std::vector<nexus::Diagnostic> &diagnostics) {
    bool has_error = false;
    for (const nexus::Diagnostic &diagnostic : diagnostics) {
        report(file, diagnostic);
        has_error = has_error || diagnostic.level == nexus::DiagnosticLevel::Error;
    }
    return has_error;
}

// Prints the token stream to stdout, even when there were lexer errors (the
// tokens around a bad character are useful to see); errors go to stderr and
// make the command fail.
int run_lex(const Args &args) {
    std::optional<std::string> source = read_file(args.input);
    if (!source) {
        std::println(stderr, "error: cannot read '{}'", args.input.string());
        return 1;
    }

    nexus::Lexer lexer(*source);
    nexus::Lexer::Result lexed = lexer.lex();
    dump_tokens(stdout, lexed.tokens);
    return report_all(args.input, lexed.diagnostics) ? 1 : 0;
}

// Reads, lexes and parses one file, reporting any errors. Stops after lexing
// if the lexer reported errors, so the parser only ever sees valid tokens.
// The Module owns its strings, so it stays valid after the source and the
// tokens are gone.
std::optional<nexus::Module> load_module(const fs::path &path) {
    std::optional<std::string> source = read_file(path);
    if (!source) {
        std::println(stderr, "error: cannot read '{}'", path.string());
        return std::nullopt;
    }

    // `source` must outlive `lexed`: token text is a string_view into it.
    nexus::Lexer lexer(*source);
    nexus::Lexer::Result lexed = lexer.lex();
    if (report_all(path, lexed.diagnostics)) {
        return std::nullopt;
    }

    nexus::Parser parser(lexed.tokens);
    std::expected<nexus::Module, nexus::Diagnostic> module = parser.parse();
    if (!module) {
        report(path, module.error());
        return std::nullopt;
    }
    return std::move(*module);
}

// Runs the whole compiler up to generated C text, reporting any errors.
std::optional<std::string> compile_to_c(const fs::path &path) {
    std::optional<nexus::Module> module = load_module(path);
    if (!module) {
        return std::nullopt;
    }
    // The name as the user gave it, like in compile errors. A named local:
    // the emitter may keep a view of it while emit() runs.
    const std::string source_name = path.string();
    nexus::CEmitter emitter(*module, source_name);
    std::expected<std::string, std::vector<nexus::Diagnostic>> c_code = emitter.emit();
    if (!c_code) {
        report_all(path, c_code.error());
        return std::nullopt;
    }
    return std::move(*c_code);
}

int run_parse(const Args &args) {
    std::optional<nexus::Module> module = load_module(args.input);
    if (!module) {
        return 1;
    }
    dump_module(stdout, *module);
    return 0;
}

int run_emit(const Args &args) {
    std::optional<std::string> c_code = compile_to_c(args.input);
    if (!c_code) {
        return 1;
    }
    std::print("{}", *c_code);
    return 0;
}

// Writes the generated C next to the executable (<out>.c) and keeps it, so
// it can be read or debugged after a build.
int run_build(const Args &args) {
    std::optional<std::string> c_code = compile_to_c(args.input);
    if (!c_code) {
        return 1;
    }

    fs::path output = output_path(args);
    fs::path c_path = output;
    c_path += ".c";
    {
        std::ofstream out(c_path, std::ios::binary);
        out << *c_code;
        if (!out) {
            std::println(stderr, "error: cannot write '{}'", c_path.string());
            return 1;
        }
    }

    auto result = compile_c(c_path, output, args.cc);
    if (!result) {
        std::println(stderr, "error: {}", result.error());
        return 1;
    }
    return 0;
}

} // namespace

int main(int argc, char **argv) {
    std::span<char *const> argv_span(argv, static_cast<std::size_t>(argc));
    if (argc == 2 && std::string_view(argv[1]) == "--version") {
        std::println("nexus {}", NEXUS_VERSION);
        return 0;
    }
    std::optional<Args> args = parse_args(argv_span);
    if (!args) {
        std::print(stderr, "{}", usage);
        return 2;
    }
    if (args->command == "build") {
        return run_build(*args);
    }
    if (args->command == "cc") {
        return run_cc(*args);
    }
    if (args->command == "lex") {
        return run_lex(*args);
    }
    if (args->command == "parse") {
        return run_parse(*args);
    }
    if (args->command == "emit") {
        return run_emit(*args);
    }
    std::println(stderr, "error: unknown command '{}'", args->command);
    std::print(stderr, "{}", usage);
    return 2;
}
