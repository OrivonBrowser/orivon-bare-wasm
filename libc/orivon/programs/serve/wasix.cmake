# For a program that picks its sources by the system it is for: the one it is for is Linux.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR wasm32)
set(CMAKE_C_COMPILER wasixcc)
set(CMAKE_CXX_COMPILER wasix++)
set(CMAKE_AR llvm-ar)
set(CMAKE_RANLIB llvm-ranlib)
set(UNIX 1)
# libm and its like are in the compiler's own sysroot, under lib/wasm32-wasi: without this find_library(m) looks for this
# computer's. The driver picks the sysroot, and says which where it is asked to show its work.
execute_process(COMMAND wasixcc -v -E -x c /dev/null OUTPUT_QUIET ERROR_VARIABLE ORIVON_SHOWN)
if(ORIVON_SHOWN MATCHES "sysroot[\" ]+([^\" \n]+)")
  set(CMAKE_LIBRARY_ARCHITECTURE wasm32-wasi)
  list(APPEND CMAKE_FIND_ROOT_PATH "${CMAKE_MATCH_1}")
endif()
# The toolchain has no clang-scan-deps, which CMake asks for in a C++20 project that uses no modules.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
