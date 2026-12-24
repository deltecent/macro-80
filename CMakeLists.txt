cmake_minimum_required(VERSION 3.15)
project(macro80 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

add_compile_options(-Wall -Wextra -Wshadow -Wconversion)

# The core library holds every module so that the tools and the unit tests can
# link against it.
add_library(macro80_core STATIC
  src/cpm.c
  src/cref80.c
  src/host.c
  src/l80_cli.c
  src/l80_cmd.c
  src/l80_fix.c
  src/l80_link.c
  src/l80_mem.c
  src/l80_out.c
  src/l80_rel.c
  src/l80_sym.c
  src/lib80_cli.c
  src/lib80_cmd.c
  src/lib80_io.c
  src/lib80_list.c
  src/lib80_mod.c
  src/m80_asm.c
  src/m80_cli.c
  src/m80_emit.c
  src/m80_expr.c
  src/m80_insn.c
  src/m80_io.c
  src/m80_list.c
  src/m80_macro.c
  src/m80_pseudo.c
  src/m80_scan.c
  src/m80_sym.c
  src/m80_tables.c
)
target_include_directories(macro80_core PUBLIC include)
target_compile_definitions(macro80_core PUBLIC _DEFAULT_SOURCE)

add_executable(m80 src/m80_main.c)
target_link_libraries(m80 PRIVATE macro80_core)

add_executable(l80 src/l80_main.c)
target_link_libraries(l80 PRIVATE macro80_core)

add_executable(lib80 src/lib80_main.c)
target_link_libraries(lib80 PRIVATE macro80_core)

add_executable(cref80 src/cref80_main.c)
target_link_libraries(cref80 PRIVATE macro80_core)

enable_testing()
file(GLOB UNIT_TESTS CONFIGURE_DEPENDS tests/unit/*.c)
foreach(test_src ${UNIT_TESTS})
  get_filename_component(test_name ${test_src} NAME_WE)
  add_executable(${test_name} ${test_src})
  target_link_libraries(${test_name} PRIVATE macro80_core)
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()

# The golden cases are compared with saved results of the genuine programs.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME golden COMMAND ${Python3_EXECUTABLE}
           ${CMAKE_SOURCE_DIR}/tests/golden/run_golden.py)
  set_tests_properties(golden PROPERTIES
                       ENVIRONMENT "M80=$<TARGET_FILE:m80>")
  add_test(NAME golden_link COMMAND ${Python3_EXECUTABLE}
           ${CMAKE_SOURCE_DIR}/tests/golden/link.py)
  set_tests_properties(golden_link PROPERTIES
                       ENVIRONMENT "M80=$<TARGET_FILE:m80>;L80=$<TARGET_FILE:l80>;LIB80=$<TARGET_FILE:lib80>;CREF80=$<TARGET_FILE:cref80>")
endif()
