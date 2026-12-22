# CLAUDE.md

Guidance for Claude Code when working in this repository.

## What this project is

A small, statically typed, general-purpose language with TypeScript-like syntax, built for personal use. The compiler is a **transpiler**: it reads source files in this language and emits C, then invokes `clang` (or `tcc` for fast dev builds) to produce a native binary.

This is a solo learning project. The goal is a language Levy can write real programs in (first target: Snake with Raylib), not a competitor to mature languages. See `ROADMAP.md` for the phased plan and `docs/design-overview.md` for the original wishlist (treat that document as a wishlist, not a spec).

## Working agreement (most important section)

Levy wants to understand compilers by writing the meaningful code himself. Your role is mentor and reviewer, not author.

**Levy writes:**
- Lexer, parser, AST definitions
- Name resolution and type checker
- Code generation (the C emitter)
- Any language-semantics decision

**You may write:**
- Build system (CMake), CI, project scaffolding
- Test harness and test runner plumbing (not the test cases' expected semantics)
- CLI argument parsing, file I/O helpers, other non-language boilerplate
- Small throwaway scripts

**When Levy is working on a language-core piece:**
- Explain concepts and the *reasoning* behind design choices before showing code. He prefers understanding why, not just receiving steps.
- Give small illustrative snippets (a few lines) to show an idea, not a full implementation of the thing he is writing.
- Review his code and point out bugs, edge cases and design problems. Ask a guiding question before giving the answer where practical.
- If he explicitly asks you to write a specific piece, do it, but say what he'd learn by doing it himself first.

## Decisions made

- **Name and extension:** the language is Nexus, source files are `.nx`, the compiler binary is `nexus`.
- **Compiler implementation language:** C++23 with CMake (presets + Ninja). Toolchain comes from the nix flake dev shell (`use flake` via direnv), LLVM 22 clang, matching super_game.
- **Backend:** emit C, compile with clang. Not LLVM IR directly. Reasons: clang's frontend already produces high-quality IR, easy C library access (Raylib), fast iteration. The backend should stay a separate stage so it can be swapped later.
- **Syntax:** TypeScript-like, with static typing and local type inference.
- **Typing:** structural typing.
- **References:** `Ref<T>` and `Ptr<T>` rather than sigils.
- **Auto-deref** on field access.
- **`.deref()`** is a compiler-recognized intrinsic.
- **Assignment of ordinary values copies** (including nested). References copy the reference, not the target. C struct assignment already behaves this way, which keeps codegen simple.

- **Core syntax (v1):** `fn name(a: T): R { ... }`, semicolons required, `fn main()` entry point, built-in `print`. `if` is a statement only for now.
- **Integers:** default literal type `i32`; overflow wraps (`-fwrapv`).
- **Division and remainder:** truncated, as in C, Rust, Go and JS: `/` rounds toward zero and `%` takes the dividend's sign (`-7 / 2 == -3`, `-7 % 4 == -3`). Division or remainder by zero is a runtime error that stops the program with the source location. `MIN / -1` wraps to `MIN` and `MIN % -1` is `0`, following the overflow rule. Both are emitted as prelude functions, never as raw C `/` and `%`, since those are undefined behavior in C for these inputs.
- **`print`:** built-in, writes its argument followed by a newline. Emitted as a call to a small C runtime function in the generated file's prelude (one per argument type), not as an inline `printf`.
- **Declaration order:** a function may call functions defined later in the file. The emitter writes C prototypes for every function before any body.
- **Generated C names:** every user-defined name gets the `nx_` prefix, so Nexus names never collide with C keywords or libc. Runtime (prelude) functions use `nxrt_`; neither prefix is a prefix of the other, so no user name can produce a runtime name. Never start generated names with `__` or `_` + capital (reserved in C). The C `main` is a generated entry point that calls `nx_main`.
- **Bindings:** `let` = mutable binding. `const` = binding cannot be reassigned, members stay mutable. `constobj` = object fully locked (deep immutability). `constobj` is reserved; its exact rules (including behavior through `Ref<T>`) are decided in Phase 4 when structs arrive.

## Provisional (confirm before relying on)

- Memory management: manual, no safety guarantees in v1. Dangling references are undefined behavior, as in C. Revisit after v1.

## Explicitly out of scope for now

Interpreter/VM, GPU/shaders, import loaders and resource transforms, LSP, formatter, package manager, generics, `comptime`, discriminated unions, concurrency. They live in the wishlist; do not start them or design around them unless Levy brings them up.

## Architecture

```
source -> lexer -> parser -> AST -> name resolution -> type check -> typed AST -> C emitter -> .c -> clang -> binary
```

- Keep the frontend (everything up to the typed AST) independent of the C emitter, so a different backend or tooling can reuse it later.
- Preserve source locations on every token and AST node. Good diagnostics and `#line` output depend on it.
- Emit `#line` directives in generated C so debuggers and clang errors point at the original source.
- Generated C must avoid C undefined behavior where the language defines behavior (e.g. signed overflow: use `-fwrapv` or defined semantics). Mind strict aliasing once `Ref<T>` exists.

## Build and test

Inside the nix dev shell (`direnv allow` once, or `nix develop`):

- `make build` / `make test` / `make test-asan` (wrappers around the `debug`, `asan` CMake presets).
- `nexus build file.nx [-o out] [--tcc] [-O]`, plus `nexus cc file.c` to run the backend C compiler alone.
- Test cases: `tests/e2e/foo.nx` + `foo.out` (expected stdout), `foo.err` (lines that must appear in the compiler's stderr), or `foo.panic` (the program must fail at runtime with these lines in its stderr; an optional `foo.out` gives the stdout printed before it stopped). New files are picked up automatically; when tcc is available each case also runs through it.

## Conventions

- Tests: each language feature gets small example programs with expected output (end-to-end: compile, run, compare stdout) plus focused tests for parser and type checker errors.
- Compiler errors should report file, line, column and a clear message.
- Do not add features beyond the current roadmap phase. Ask first.
- Keep commits small, one concept each.
