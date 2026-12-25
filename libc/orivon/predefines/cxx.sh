#!/bin/bash
# cxx.sh <sysroot>...: makes the C++ library the toolchain built agree with this C library and with a program that is told it
# is on Linux and not on WASI.
#
# libc++ waits on 32-bit words where __linux__ is defined and on 64-bit ones elsewhere, and the toolchain built libc++.a the
# second way: without this a program that uses std::atomic::wait, latch, semaphore or barrier does not link. A program is
# also not told __wasi__ (scripts/wasixcc), and libc++'s headers ask for it: they ask for __orivon__ as
# well, so that what they declare stays what libc++.a was built with. Running it again changes nothing.
set -eu
both='(defined(__wasi__) || defined(__orivon__))'
for root in "$@"; do
  for header in "$root"/include/c++/v1/__atomic/contention_t.h "$root"/include/c++/v1/__cxx03/__atomic/contention_t.h; do
    [ -f "$header" ] || continue
    sed -i 's/^#if defined(__linux__) || /#if (defined(__linux__) \&\& !defined(__wasi__)) || /' "$header"
    grep -q '^#if (defined(__linux__) && !' "$header" || { echo "cxx.sh: $header is not the header this knows" >&2; exit 1; }
  done
  asking=$(grep -rl 'defined(__wasi__)' "$root/include/c++/v1" 2> /dev/null || true)
  for header in $asking; do sed -i "/__orivon__/!s/defined(__wasi__)/$both/g" "$header"; done
done
