include(FetchContent)

FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v3.16.1
)

FetchContent_MakeAvailable(Catch2)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)

add_executable(unit ast.cpp combinator.cpp generator.cpp grammar.cpp helpers.cpp left_recursion.cpp)
target_link_libraries(unit PRIVATE Catch2::Catch2WithMain pegpp)
target_compile_options(unit PRIVATE -Wall -Wextra)
target_compile_definitions(unit PRIVATE PEGPP_EXAMPLES_DIR="${PROJECT_SOURCE_DIR}/examples")
catch_discover_tests(unit)

# The command line tool, run on the example grammars.
set(EXAMPLES ${PROJECT_SOURCE_DIR}/examples)
add_test(NAME cli.arithmetic
         COMMAND parser ${EXAMPLES}/arithmetic.peg ${EXAMPLES}/arithmetic.txt)
add_test(NAME cli.json COMMAND parser ${EXAMPLES}/json.peg ${EXAMPLES}/sample.json)
add_test(NAME cli.peg_parses_itself COMMAND parser ${EXAMPLES}/peg.peg ${EXAMPLES}/peg.peg)
add_test(NAME cli.rejects_bad_input
         COMMAND parser ${EXAMPLES}/arithmetic.peg ${EXAMPLES}/json.peg)
set_tests_properties(cli.rejects_bad_input PROPERTIES WILL_FAIL TRUE)
add_test(NAME cli.usage COMMAND parser)
set_tests_properties(cli.usage PROPERTIES WILL_FAIL TRUE)
