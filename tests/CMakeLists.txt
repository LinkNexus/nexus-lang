find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(NEXUS_TCC tcc)

set(RUN_CASE ${CMAKE_CURRENT_SOURCE_DIR}/run_case.py)
set(WORK_DIR ${CMAKE_CURRENT_BINARY_DIR}/work)

add_test(NAME driver.version COMMAND nexus --version)
set_tests_properties(driver.version PROPERTIES PASS_REGULAR_EXPRESSION "^nexus [0-9]")

# Every source file under toolchain/ and e2e/ is one test, named
# <dir>.<stem>. New files are picked up on the next build (CONFIGURE_DEPENDS),
# no CMake edit needed.
#   toolchain/*.c   hand-written C through `nexus cc`: proves the backend works
#   e2e/*.nx        language programs through `nexus build`
#   lex/*.nx        token dumps through `nexus lex` (registered below)
#   parse/*.nx      syntax-tree dumps through `nexus parse` (registered below)
#   emit/*.nx       generated C through `nexus emit` (registered below)
file(GLOB_RECURSE CASES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/toolchain/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/e2e/*.nx
)
foreach(case IN LISTS CASES)
    file(RELATIVE_PATH rel ${CMAKE_CURRENT_SOURCE_DIR} ${case})
    get_filename_component(dir ${rel} DIRECTORY)
    get_filename_component(stem ${rel} NAME_WE)
    string(REPLACE "/" "." name "${dir}.${stem}")

    add_test(NAME ${name}
        COMMAND ${Python3_EXECUTABLE} ${RUN_CASE}
            --nexus $<TARGET_FILE:nexus> --work-dir ${WORK_DIR}/${dir} ${case})

    # Toolchain cases also run through the optimized (-O) backend path.
    if(dir STREQUAL "toolchain")
        add_test(NAME ${name}.O2
            COMMAND ${Python3_EXECUTABLE} ${RUN_CASE}
                --nexus $<TARGET_FILE:nexus> --work-dir ${WORK_DIR}/${dir} --optimize ${case})
    endif()

    # tcc is optional (not packaged for every platform); when present, run
    # every case through it as well.
    if(NEXUS_TCC)
        add_test(NAME ${name}.tcc
            COMMAND ${Python3_EXECUTABLE} ${RUN_CASE}
                --nexus $<TARGET_FILE:nexus> --work-dir ${WORK_DIR}/${dir} --tcc ${case})
    endif()
endforeach()

# Stage dumps: lex/*.nx through `nexus lex`, parse/*.nx through `nexus parse`,
# emit/*.nx through `nexus emit`. Nothing is compiled or run, so no -O or tcc
# variants.
foreach(stage IN ITEMS lex parse emit)
    file(GLOB STAGE_CASES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${stage}/*.nx)
    foreach(case IN LISTS STAGE_CASES)
        get_filename_component(stem ${case} NAME_WE)
        add_test(NAME ${stage}.${stem}
            COMMAND ${Python3_EXECUTABLE} ${RUN_CASE}
                --nexus $<TARGET_FILE:nexus> --work-dir ${WORK_DIR}/${stage}
                --dump ${stage} ${case})
    endforeach()
endforeach()
