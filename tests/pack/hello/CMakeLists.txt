cmake_minimum_required(VERSION 4.0)
find_package(cmake-bare REQUIRED PATHS node_modules/cmake-bare)
project(pack_hello C)
add_bare_module(pack_hello)
target_sources(${pack_hello} PRIVATE binding.c)
# The library that the pack's libraries.sh built.
target_link_libraries(${pack_hello} PRIVATE "${CMAKE_BINARY_DIR}/pack-words/libwords.a")
