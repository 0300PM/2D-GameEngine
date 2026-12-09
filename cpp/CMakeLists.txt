cmake_minimum_required(VERSION 3.20)

project(b2d LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif ()

option(B2D_BUILD_EXAMPLES "Build example games" ON)
option(B2D_BUILD_TESTS "Build engine tests" ON)
option(B2D_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)
option(B2D_FAST_MATH "Enable fast floating point math" OFF)

add_subdirectory(engine)
add_subdirectory(studio)

if (B2D_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif ()

if (B2D_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif ()
