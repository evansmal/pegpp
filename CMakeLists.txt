cmake_minimum_required(VERSION 3.22)
project(pegpp LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_library(pegpp src/ast.cpp src/combinator.cpp src/generator.cpp src/grammar.cpp src/parser.cpp)
target_include_directories(pegpp PUBLIC src)
target_compile_features(pegpp PUBLIC cxx_std_20)
target_compile_options(pegpp PRIVATE -Wall -Wextra)

add_executable(parser src/main.cpp)
target_link_libraries(parser PRIVATE pegpp)
target_compile_options(parser PRIVATE -Wall -Wextra)

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    include(CTest)
endif()

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME AND BUILD_TESTING)
    message(STATUS "Unit tests have been enabled")
    add_subdirectory(tests)
endif()
