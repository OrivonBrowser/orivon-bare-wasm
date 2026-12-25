cmake_minimum_required(VERSION 4.0)

# RocksDB, librocksdb and libuv with the programs of this folder, without Bare. The same file builds for WASIX (with
# bare/cmake/wasix.cmake) and for this computer, so that both columns of a comparison come from one source.
project(rocks C CXX)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
file(REAL_PATH "${ROOT}/src" SRC)

# What librocksdb's own CMakeLists.txt sets.
set(PORTABLE ON CACHE STRING "" FORCE)
set(WITH_TESTS OFF CACHE BOOL "" FORCE)
set(WITH_BENCHMARK_TOOLS OFF CACHE BOOL "" FORCE)
set(WITH_CORE_TOOLS OFF CACHE BOOL "" FORCE)
set(WITH_TOOLS OFF CACHE BOOL "" FORCE)
set(WITH_GFLAGS OFF CACHE BOOL "" FORCE)
set(WITH_LIBURING OFF CACHE BOOL "" FORCE)
set(USE_RTTI OFF CACHE BOOL "" FORCE)
set(FAIL_ON_WARNINGS OFF CACHE BOOL "" FORCE)
set(ROCKSDB_SKIP_THIRDPARTY ON CACHE BOOL "" FORCE)
set(ROCKSDB_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(ARTIFACT_SUFFIX _facebook)
set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
add_subdirectory("${SRC}/rocksdb" rocksdb EXCLUDE_FROM_ALL)
set_source_files_properties("${SRC}/rocksdb/db/c.cc" TARGET_DIRECTORY rocksdb_facebook PROPERTIES HEADER_FILE_ONLY ON)

set(LIBUV_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(LIBUV_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
if(WASIX)
  set(CMAKE_SYSTEM_NAME WASI) # libuv knows this system as WASI.
endif()
set(ROCKS_LIBUV "${SRC}/libuv" CACHE PATH "The libuv to build")
add_subdirectory("${ROCKS_LIBUV}" libuv EXCLUDE_FROM_ALL)
if(WASIX)
  set(CMAKE_SYSTEM_NAME WASIX)
endif()

# RocksDB's own release build has no asserts: with them it also compiles in its test hooks.
target_compile_definitions(rocksdb_facebook PRIVATE NDEBUG)

if(WASIX)
  add_link_options(-Wl,-z,stack-size=8388608)
endif()

add_library(rocks_c STATIC "${SRC}/librocksdb/src/rocksdb.cc")
target_include_directories(rocks_c PUBLIC "${SRC}/librocksdb/include" "${SRC}/rocksdb/include")
target_compile_features(rocks_c PRIVATE cxx_std_20)
target_compile_definitions(rocks_c PRIVATE _GNU_SOURCE _FILE_OFFSET_BITS=64)
target_compile_options(rocks_c PRIVATE -fno-rtti)
target_link_libraries(rocks_c PUBLIC rocksdb_facebook uv_a)

if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/drive.cc")
  add_executable(drive drive.cc)
  target_compile_features(drive PRIVATE cxx_std_20)
  target_compile_options(drive PRIVATE -fno-rtti)
  target_include_directories(drive PRIVATE "${SRC}/rocksdb/include")
  target_link_libraries(drive PRIVATE rocksdb_facebook)
endif()

# librocksdb's own tests. Its CMakeLists.txt lists them; every C file of the folder is one.
file(GLOB own "${SRC}/librocksdb/test/*.c")
foreach(file ${own})
  get_filename_component(name "${file}" NAME_WE)
  add_executable("own-${name}" EXCLUDE_FROM_ALL "${file}")
  set_target_properties("own-${name}" PROPERTIES LINKER_LANGUAGE CXX)
  target_link_libraries("own-${name}" PRIVATE rocks_c)
  target_compile_options("own-${name}" PRIVATE -UNDEBUG) # They check with assert().
  list(APPEND names "own-${name}")
endforeach()
add_custom_target(own DEPENDS ${names})
