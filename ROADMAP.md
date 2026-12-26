# ROADMAP

Phased plan. Each phase ends with something that runs. Do not start a phase until the previous one's "Done when" is true. Levy writes the language-core code (see `CLAUDE.md`).

Time estimates are rough guesses for evenings/weekends alongside a Werkstudent job and thesis.

## Phase 0: Setup and decisions

- ~~Decide the language name, file extension and compiler implementation language.~~ Nexus, `.nx`, C++23 + CMake + nix flake.
- ~~Repo skeleton, CMake build, test runner that compiles and runs example programs and compares output.~~ Done.
- ~~Install `clang` and `tcc`; confirm both compile a hand-written C file.~~ Both come from the dev shell; `tests/toolchain/hello.c` passes through each.

**Done when:** `cmake --build` works and a trivial test passes.

## Phase 1: Hello pipeline

The smallest possible end-to-end path.

- Lexer: identifiers, integer literals, `fn`, `(`, `)`, `{`, `}`, `;`.
- Parser for `fn main() { print(42); }`, with a built-in `print` for integers.
- AST, C emitter producing a `.c` file, driver invoking clang.
- Source locations on tokens and nodes from the start.

**Done when:** `nexus build hello.nx && ./hello` prints `42`. Done.

## Phase 2: Expressions and control flow

- Types `i32`, `bool`; `let` bindings; arithmetic, comparison and logical operators with precedence.
- `if`/`else`, `while`.
- Functions with parameters and return values; calls.
- Emit `#line` directives.
- A minimal semantic checker (`src/frontend/checker`), between the parser and the emitter: it checks names, calls and the types `i32`/`bool`, and records each expression's type in a side table keyed by `NodeId`. Phase 2 needs it because `bool`, bindings and parameters already depend on types. The emitter only sees programs the checker accepted and reports no errors itself.
- Source spans (a range, not a single point) on tokens and AST nodes, and diagnostics that show the source line with the span underlined. Its own step, right after the checker, while the AST is still small.

**Done when:** recursive Fibonacci and a prime-counting loop run and print correct results.

## Phase 3: Type checking

Extends the Phase 2 checker; it does not start from scratch.

- Name resolution with scopes; helpful errors for unknown names.
- Explicit annotations (`let x: i32 = 1`) plus local inference (`let x = 1`).
- Type errors with file, line and column.
- More numeric types (`i64`, `f32`, `f64`, `u8`) and explicit casts.

**Done when:** a set of ill-typed programs each produce a clear error, and well-typed ones still compile.

## Phase 4: Structs and arrays

- Struct declarations, literals, field access.
- Value-copy semantics on assignment and when passing arguments.
- Fixed-size arrays and indexing; strings as a minimal byte-slice type (decide representation here).
- Structural typing for anonymous object types (decide the minimal rule first and write it down).

**Done when:** a program with nested structs demonstrates that copies are independent.

## Phase 5: References

- `Ref<T>`, `Ptr<T>`, taking a reference, auto-deref on field access, `.deref()` intrinsic.
- Manual allocation (`alloc`/`free`) with no safety checks yet.
- Write down which cases are undefined behavior, and check strict-aliasing implications for the emitted C.

**Done when:** a linked list and a function mutating its caller's struct through a `Ref` work.

## Phase 6: C interop

- `extern fn` declarations that map to C functions; linking extra libraries and headers from the build command.
- Mapping rules for primitive types, structs and pointers across the boundary.

**Done when:** a program calls `printf` or a small C library through `extern fn`.

## Phase 7: Milestone program

- Write Snake (or another small game) with Raylib, in the language.
- Keep a running list of missing features and annoyances; this decides what comes next.

**Done when:** the game is playable.

## Phase 8: Pick one feature

Choose based on what Phase 7 hurt most. Candidates: generics, discriminated unions with pattern matching, modules and imports, `comptime`, `Result` and error handling.

## Later, only if wanted

Interpreter/VM, LLVM backend, GPU targets, resource-loading imports, LSP, formatter, package manager. See `docs/design-overview.md`.

## Risks to watch

- **Scope creep:** the wishlist is much bigger than one person can build. Anything not in the current phase goes on a list, not into the code.
- **Reference safety:** deep-copy values plus references raises lifetime questions. v1 answer is "undefined behavior like C". Revisit deliberately, not by accident.
- **Perfectionism on syntax:** change syntax cheaply early; avoid long design debates before Phase 7 produces real programs.
