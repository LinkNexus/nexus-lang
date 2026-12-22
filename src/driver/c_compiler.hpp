#pragma once

#include <expected>
#include <filesystem>
#include <string>

namespace nexus::driver {

enum class Backend { Clang, Tcc };

struct CCompileOptions {
    Backend backend = Backend::Clang;
    bool optimize = false;
};

// Compiles one C file into an executable by running clang or tcc as a child
// process (no shell, so paths with spaces or quotes are safe). The compiler's
// own diagnostics go straight to our stderr. On failure, returns a one-line
// reason; on success, nothing.
std::expected<void, std::string> compile_c(
    const std::filesystem::path &c_file,
    const std::filesystem::path &output,
    const CCompileOptions &options
);

} // namespace nexus::driver
