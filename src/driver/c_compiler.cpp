#include "driver/c_compiler.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <format>
#include <spawn.h>
#include <sys/wait.h>
#include <vector>

extern char **environ;

namespace nexus::driver {

namespace {

// NEXUS_CC / NEXUS_TCC let you point at a specific binary without touching
// PATH, e.g. to try a newer clang.
std::string compiler_program(Backend backend) {
    const char *env = std::getenv(backend == Backend::Clang ? "NEXUS_CC" : "NEXUS_TCC");
    if (env != nullptr && *env != '\0') {
        return env;
    }
    return backend == Backend::Clang ? "clang" : "tcc";
}

std::vector<std::string> compiler_args(
    const std::filesystem::path &c_file,
    const std::filesystem::path &output,
    const CCompileOptions &options
) {
    std::vector<std::string> args{compiler_program(options.backend)};
    if (options.backend == Backend::Clang) {
        // -fwrapv: the language defines signed overflow as wrapping
        // (CLAUDE.md), which C leaves undefined. -g plus the #line directives
        // the emitter will write make debuggers show .nx source.
        args.insert(args.end(), {"-std=c11", "-fwrapv", "-g"});
        args.emplace_back(options.optimize ? "-O2" : "-O0");
    } else {
        // tcc does not optimize and its arithmetic already wraps.
        args.emplace_back("-g");
    }
    args.insert(args.end(), {"-o", output.string(), c_file.string()});
    return args;
}

} // namespace

std::expected<void, std::string> compile_c(
    const std::filesystem::path &c_file,
    const std::filesystem::path &output,
    const CCompileOptions &options
) {
    std::vector<std::string> args = compiler_args(c_file, output, options);
    std::vector<char *> argv;
    argv.reserve(args.size() + 1);
    for (std::string &arg : args) {
        argv.push_back(arg.data());
    }
    argv.push_back(nullptr);

    pid_t pid = 0;
    int rc = posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ);
    if (rc != 0) {
        return std::unexpected(std::format("cannot run '{}': {}", args[0], std::strerror(rc)));
    }

    int status = 0;
    while (waitpid(pid, &status, 0) == -1) {
        if (errno != EINTR) {
            return std::unexpected(std::format("waiting for '{}': {}", args[0], std::strerror(errno)));
        }
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        return {};
    }
    if (WIFSIGNALED(status)) {
        return std::unexpected(std::format("'{}' killed by signal {}", args[0], WTERMSIG(status)));
    }
    return std::unexpected(
        std::format("'{}' failed with exit code {}", args[0], WEXITSTATUS(status))
    );
}

} // namespace nexus::driver
