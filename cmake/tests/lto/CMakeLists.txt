cmake_minimum_required(VERSION 3.20)
project(LtoJobLimits CXX)
include(../../Lto.cmake)
enable_language(C)

if(NOT "-flto=1" IN_LIST CMAKE_CXX_COMPILE_OPTIONS_IPO)
    message(FATAL_ERROR "C++ ignored ANYPS5_LTO_JOBS=1")
endif()
if(CMAKE_C_COMPILER_ID STREQUAL "GNU" AND NOT "-flto=1" IN_LIST CMAKE_C_COMPILE_OPTIONS_IPO)
    message(FATAL_ERROR "C ignored ANYPS5_LTO_JOBS=1")
endif()

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/probe.c" "int probe(void) { return 0; }\n")
add_library(probe SHARED "${CMAKE_CURRENT_BINARY_DIR}/probe.c")
