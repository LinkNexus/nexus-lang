# Layout follows the architecture in CLAUDE.md:
#   frontend/  source -> tokens -> AST -> (later) typed AST. Must never
#              include anything from backend/, so other backends or tools
#              can reuse it. Can become its own library target to enforce that.
#   backend/   typed AST -> C (the emitter, from Phase 1 on).
#   driver/    CLI, file I/O, invoking clang/tcc.
# Files are listed explicitly; add new .cpp files here.
add_executable(nexus
    driver/main.cpp
    driver/c_compiler.cpp
    driver/dump.cpp
    backend/c_emitter.cpp
    frontend/lexer.cpp
    frontend/parser.cpp
    frontend/checker.cpp
)
target_include_directories(nexus PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(nexus PRIVATE NEXUS_VERSION="${PROJECT_VERSION}")
target_link_libraries(nexus PRIVATE nexus-warnings)
