# The CMake toolchain file for WASIX: `. scripts/env.sh` puts the compilers it names on PATH.
# The system is named WASIX, so Bare's host name comes out as `wasix-wasm32`: a `wasi-*` host makes cmake-bare build each add-on
# as a program of its own, and here they are all linked into one.
set(CMAKE_SYSTEM_NAME WASIX)
set(CMAKE_SYSTEM_VERSION 1)
set(CMAKE_SYSTEM_PROCESSOR wasm32)
list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}")

set(CMAKE_C_COMPILER wasixcc)
set(CMAKE_CXX_COMPILER wasix++)
set(CMAKE_ASM_COMPILER wasixcc)
set(CMAKE_AR wasixar CACHE FILEPATH "")
set(CMAKE_RANLIB wasixranlib CACHE FILEPATH "")
foreach(lang C CXX ASM)
  set(CMAKE_${lang}_COMPILER_AR wasixar CACHE FILEPATH "")
  set(CMAKE_${lang}_COMPILER_RANLIB wasixranlib CACHE FILEPATH "")
endforeach()

# The sources here know this system by __wasi__ and their patches. scripts/wasixcc takes __wasi__ back and says __linux__, as programs
# built for Linux want it: with __linux__ libuv and BoringSSL do not compile and Bare says it is linux-wasm32. Both are undone here.
# What an assert says of its file starts at this repository, so the program names no folder of the computer that built it.
get_filename_component(bw_root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
foreach(lang C CXX ASM)
  set(CMAKE_${lang}_FLAGS_INIT "-D__wasix__=1 -D__wasi__=1 -U__linux__ -U__linux -Ulinux -ffile-prefix-map=${bw_root}/=")
endforeach()

# Release is built as the published Bare is, without asserts: some libraries behave otherwise with them (libudx prints what it does).
# Asserts is the same with them, to find out why something fails: Bare and its add-ons check every result with one.
foreach(lang C CXX)
  set(CMAKE_${lang}_FLAGS_RELEASE "-O2 -DNDEBUG" CACHE STRING "")
  set(CMAKE_${lang}_FLAGS_ASSERTS "-O2" CACHE STRING "")
endforeach()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
