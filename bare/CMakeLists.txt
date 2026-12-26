cmake_minimum_required(VERSION 4.0)

# One program: Bare's sidecar runtime, Bare, its engine, libuv and the add-ons that addons.json lists. Each source and each add-on
# is built by its own CMakeLists.txt. This file only says where the sources are and what is linked. See README.md.

set(BW_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(BW_SRC "${BW_ROOT}/src")
file(REAL_PATH "${BW_SRC}" BW_SRC)

# Holepunch's CMake packages, from the one node_modules beside the sources.
foreach(package bare fetch fuzz harden prelude test ucd npm)
  set(cmake-${package}_DIR "${BW_SRC}/node_modules/cmake-${package}" CACHE PATH "" FORCE)
endforeach()
# The bundler runs on this computer, so it is a published copy with its own add-ons, apart from the sources.
set(bundler "${BW_SRC}/.bundler/node_modules/cmake-bare-bundle")
if(NOT EXISTS "${bundler}")
  set(bundler "${BW_SRC}/node_modules/cmake-bare-bundle")
endif()
set(cmake-bare-bundle_DIR "${bundler}" CACHE PATH "" FORCE)
foreach(package gn napi)
  set(cmake-${package}_DIR "${CMAKE_CURRENT_LIST_DIR}/cmake/cmake-${package}" CACHE PATH "" FORCE)
endforeach()

include(cmake/fetch.cmake)
find_package(cmake-bare REQUIRED)
find_package(cmake-bare-bundle REQUIRED)
find_package(cmake-prelude REQUIRED)

project(bare_wasm C CXX ASM)

set(BARE_ENGINE "github:holepunchto/libqjs#8a33991" CACHE STRING "" FORCE)
set(BARE_DYNAMIC_ADDONS OFF CACHE BOOL "" FORCE)
set(BARE_FILE_SYSTEM_MODULES ON CACHE BOOL "" FORCE)
set(BARE_CLI OFF CACHE BOOL "" FORCE)
set(LIBUV_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
# The C++ here uses no modules, and the toolchain has no program that looks for them.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# libuv's own CMakeLists.txt knows this system as WASI.
set(CMAKE_SYSTEM_NAME WASI)
fetch_package("github:libuv/libuv@1.53.0")
set(CMAKE_SYSTEM_NAME WASIX)

fetch_package("github:holepunchto/bare@1.40.2")

set(sidecar "${BW_SRC}/bare-sidecar")

add_bare_bundle(
  bare_wasm_bundle
  WORKING_DIRECTORY "${sidecar}"
  ENTRY lib/runtime.js
  OUT "${CMAKE_CURRENT_BINARY_DIR}/runtime.bundle.h"
  BUILTINS "${CMAKE_CURRENT_LIST_DIR}/addons.json"
)

# The bytecode of Bare's own scripts, so that no start and no thread compiles them.
set(engine_object "$<FILTER:$<TARGET_OBJECTS:qjs>,INCLUDE,/quickjs[.]c[.]o$>")
file(GLOB precompile_sources "${BW_SRC}/quickjs/*.[ch]")
add_custom_command(
  OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/precompiled.c" "${CMAKE_CURRENT_BINARY_DIR}/precompile/precompiled.bin"
  COMMAND node "${CMAKE_CURRENT_LIST_DIR}/precompile/precompile.mjs" "${BW_SRC}" "${CMAKE_CURRENT_BINARY_DIR}"
    "${BW_SRC}/bare/src/bare.js.h" "${CMAKE_CURRENT_BINARY_DIR}/runtime.bundle.h" "${engine_object}"
  DEPENDS
    ${precompile_sources}
    "${CMAKE_CURRENT_LIST_DIR}/precompile/precompile.mjs"
    "${CMAKE_CURRENT_LIST_DIR}/precompile/precompile.c"
    "${BW_SRC}/libqjs/src/precompiled.h"
    "${BW_SRC}/bare/src/bare.js.h"
    "${CMAKE_CURRENT_BINARY_DIR}/runtime.bundle.h"
    "${engine_object}"
    bare_bundle
  VERBATIM
)

add_executable_target(
  bare_wasm
  SOURCES
    "${sidecar}/lib/runtime.c"
    "${CMAKE_CURRENT_BINARY_DIR}/runtime.bundle.h"
    "${CMAKE_CURRENT_LIST_DIR}/tags.s"
    "${CMAKE_CURRENT_BINARY_DIR}/precompiled.c"
    "${CMAKE_CURRENT_LIST_DIR}/intl/intl.c"
  FEATURES
    c_std_11
  LINK
    $<LINK_LIBRARY:WHOLE_ARCHIVE,bare::static>
    rlimit::static
  STRIP OFF
  INSTALL OFF
  EXPORT OFF
)

# Where a script's Intl comes from (intl/). It takes its place in every context that the engine makes.
target_include_directories(bare_wasm_executable PRIVATE "${BW_SRC}/quickjs")
set_property(SOURCE intl/intl.c PROPERTY COMPILE_OPTIONS -Wno-c23-extensions)
set_property(SOURCE intl/intl.c PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/intl/intl.js")

set_property(SOURCE tags.s PROPERTY COMPILE_OPTIONS -Wno-unused-command-line-argument)

set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/precompiled.c" PROPERTY COMPILE_OPTIONS -Wno-c23-extensions)
set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/precompiled.c" PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/precompile/precompiled.bin")

target_include_directories(bare_wasm_executable PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${BW_SRC}/libqjs/src")

# QuickJS checks its own stack use against the stack it runs on: 8 MB for the main thread.
target_link_options(bare_wasm_executable PRIVATE -Wl,-z,stack-size=8388608)

# Every add-on is linked in, so nothing is loaded at run time and nothing needs to be exported or to be movable. The program is a third smaller for it, and
# each thread, which makes an instance of its own, holds less. A program that loads add-ons is linked without these two lines and without tags.s.
target_link_options(bare_wasm_executable PRIVATE -sMODULE_KIND=static-main -Wl,--no-export-dynamic)

# The C library comes with debug information that is as large as the program. Function names stay, for the traces of a trap.
target_link_options(bare_wasm_executable PRIVATE -Wl,--strip-debug)

set_target_properties(bare_wasm_executable PROPERTIES OUTPUT_NAME bare)

link_bare_modules(
  bare_wasm::executable
  FROM "${CMAKE_CURRENT_LIST_DIR}/addons.json"
  WORKING_DIRECTORY "${BW_SRC}"
  EXCLUDE_FROM bare::static
)

# A pack: a second program with all of the one above and the add-ons of its addons.json (README.md).
if(BW_MORE)
  include(cmake/more.cmake)
endif()
