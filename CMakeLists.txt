cmake_minimum_required(VERSION 4.0)

find_package(cmake-fetch REQUIRED PATHS node_modules/cmake-fetch)
find_package(cmake-prelude REQUIRED PATHS node_modules/cmake-prelude)
find_package(cmake-test REQUIRED PATHS node_modules/cmake-test)

project(json LANGUAGES C VERSION 0.0.0)

fetch_package("github:holepunchto/libutf")

add_library_targets(
  json
  HEADERS
    include/json.h
  FEATURES
    c_std_99
  SOURCES
    src/json.c
  LINK
    utf::<TYPE>
)

add_test_subdirectory(test)
