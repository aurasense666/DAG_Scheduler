cmake_minimum_required(VERSION 3.20)
project(lab9 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR
    CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    add_compile_options(-Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

enable_testing()

add_subdirectory(scheduler)

option(BUILD_BACKEND "Build userver backend" ON)
option(BUILD_GUI "Build Qt GUI client" ON)

if (BUILD_BACKEND)
    add_subdirectory(userver)
endif()

if (BUILD_GUI)
    add_subdirectory(qt)
endif()
