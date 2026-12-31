#!/bin/bash
# kit.sh <work folder>: the kit's commands and toolchain files, in a kit laid out from this tree and the toolchain: what a
# developer's build system does with them. Needs scripts/env.sh sourced and the eh, fork and pic sysroots; cmake where there
# is one. SHIM is a checkout of orivon-shim, which runs what a CMake check builds.
set -u
work=$(cd "$1" && pwd); ROOT=$(cd "$(dirname "$0")/../.." && pwd); T=${BW_TOOLS:?}; : "${SHIM:?}"
kit=$work/kit; mkdir -p "$kit/toolchain" "$work/bin"
cp -r "$ROOT/libc/kit/bin" "$ROOT/libc/kit/libexec" "$ROOT/libc/kit/share" "$kit/"
for f in "$T"/wasixccenv "$T"/bin "$T"/llvm "$T"/binaryen "$T"/llvm-forkpic; do ln -s "$f" "$kit/toolchain/"; done
ln -s "${WASIXCC_SYSROOT_PREFIX:-$ROOT/build/sysroots}" "$kit/sysroots"
echo "builds eh fork pic" > "$kit/VERSION"
printf '#!/bin/sh\nexec node --experimental-wasm-exnref "%s/scripts/wasix-run.mjs" "$@"\n' "$SHIM" > "$work/bin/wasix-run"; chmod +x "$work/bin/wasix-run"
export PATH=$kit/bin:$work/bin:$PATH
failed=0
ok () { local what=$1; shift; if "$@" > "$work/step.log" 2>&1; then echo "PASS $what"; else echo "FAIL $what: $(grep -m1 -iE 'error|fail' "$work/step.log" | cut -c1-160)"; failed=1; fi; }
printf '#include <stdio.h>\n#include <sys/wait.h>\n#include <unistd.h>\nint main(void){int s=1;pid_t p=fork();if(p==0)_exit(0);waitpid(p,&s,0);puts("forked");return s!=0;}\n' > "$work/forks.c"
echo 'int main(void){return 0;}' > "$work/host.c"

mkdir -p "$work/lib" "$work/one" && cd "$work/one" || exit 1
# libtool writes a run path as two arguments.
ORIVON_BUILD=pic ok "a run path in two arguments" orivon-cc "$work/host.c" -Wl,-rpath -Wl,"$work/lib" -o h.wasm

# What the compiler gets wrong by itself, and the wrapper mends (scripts/wasixcc): what each prints is what Linux printed.
as_linux () { local tool=$1 source=$2; shift 2; "$tool" -w "$@" "$ROOT/$source" -o it.wasm && wasix-run it.wasm > it.out; echo "exit $?" >> it.out; diff "${ROOT:?}/${source%.*}.expected" it.out; }
ok "a multiply and an add made one by -ffast-math" as_linux orivon-cc libc/orivon/core/tests/fused.c -O2 -ffast-math
for flags in -O0 -O2 "-O2 -flto"; do
  # shellcheck disable=SC2086
  ok "a thread_local first used in a catch block, $flags" as_linux orivon-c++ libc/orivon/eh/tests/thread-local-in-catch.cpp $flags
done
ORIVON_BUILD=pic ok "the same in the pic build" as_linux orivon-c++ libc/orivon/eh/tests/thread-local-in-catch.cpp -O2
for build in eh pic; do
  ORIVON_BUILD=$build ok "a structure handed on by value in the last call, $build" as_linux orivon-c++ libc/orivon/tailcalls/tests/by-value.cpp -O2 -std=c++20
done
printf 'int main(void){return 0;}\n' > quiet.c
ok "neither flag is a warning" bash -c 'orivon-cc -Werror -Wall -c quiet.c -o quiet.o && orivon-cc -Werror quiet.o -o quiet.wasm'
for build in eh fork pic; do
  ORIVON_BUILD=$build ok "-fsyntax-only writes nothing, $build" bash -c 'rm -rf only && mkdir only && cd only && orivon-cc -Werror -fsyntax-only ../quiet.c && [ -z "$(ls)" ] && ! orivon-cc -fsyntax-only -x c - <<< "int main(void){return x;}" 2> /dev/null'
done
printf '#include <stdio.h>\nint f(int x){if(x>2)return 1;return 0;}\nint main(void){int n=0;for(int i=0;i<5;i++)n+=f(i);printf("%%d\\n",n);return 0;}\n' > counted.c
# The counts are written where the object was built, below the folder the program sees as its root.
for build in eh fork pic; do
  ORIVON_BUILD=$build ok "--coverage writes its counts, $build" bash -c 'rm -rf seen counted.gc*; mkdir seen; orivon-cc --coverage -c counted.c -o counted.o && [ -s counted.gcno ] && orivon-cc --coverage counted.o -lgcov -o counted.wasm && [ "$(wasix-run --dir seen counted.wasm)" = 2 ] && [ -s "seen$PWD/counted.gcda" ]'
  ORIVON_BUILD=$build ok "-fprofile-instr-generate writes its counts, $build" bash -c 'rm -rf seen; mkdir seen; orivon-cc -fprofile-instr-generate counted.c -o counted.wasm && [ "$(wasix-run --dir seen counted.wasm)" = 2 ] && [ -s seen/default.profraw ]'
done

# Old C as gcc 13 takes it, and one variable that several files define.
printf 'counter;\nadd(a, b) { return a + b; }\nmain() { char *p = malloc(4); strcpy(p, "ok"); printf("%%d %%s %%d\\n", add(2, 3), p, later(4)); return counter; }\nlater(x) int x; { return x * 2; }\n' > old.c
printf 'int shared; int row[4]; char *name;\nvoid set(void){shared=5;row[2]=7;}\n' > one.c
printf '#include <stdio.h>\nint shared; int row[4]; char *name = "init"; void set(void);\nint main(void){set();printf("%%d %%d %%s\\n", shared, row[2], name);return 0;}\n' > two.c
for build in eh fork pic; do
  ORIVON_BUILD=$build ok "C with no types and no declarations, $build" bash -c 'orivon-cc old.c -o old.wasm && [ "$(wasix-run old.wasm)" = "5 ok 8" ] && ! orivon-cc -Werror -c old.c'
  ORIVON_BUILD=$build ok "-fcommon makes one variable of several, $build" bash -c '! orivon-cc one.c two.c -o c.wasm 2> /dev/null && orivon-cc -fcommon -O2 one.c two.c -o c.wasm && [ "$(wasix-run c.wasm)" = "5 7 init" ] && orivon-cc -fcommon -g -MMD -c one.c && grep -q "^one.o: one.c" one.d && orivon-cc -fcommon -c two.c -o 2.o && orivon-cc one.o 2.o -o d.wasm && [ "$(wasix-run d.wasm)" = "5 7 init" ]'
done

command -v cmake > /dev/null || { echo "SKIP cmake: this computer has none"; exit $failed; }
mkdir -p "$work/app" "$work/check"
cp "$work/forks.c" "$work/app/"
printf 'cmake_minimum_required(VERSION 3.16)\nproject(app C)\nadd_executable(app forks.c)\n' > "$work/app/CMakeLists.txt"
ok "CMake with flags of its own keeps the build" bash -c 'cmake -S "$0/app" -B "$0/app/out" -DCMAKE_TOOLCHAIN_FILE="$1/share/orivon.cmake" -DORIVON_BUILD=fork -DCMAKE_C_FLAGS=-O2 && cmake --build "$0/app/out" && wasix-run "$0/app/out/app"' "$work" "$kit"
mkdir -p "$work/both" && echo 'int seven(void){return 7;}' > "$work/both/seven.c"
printf '#include <stdio.h>\nint seven(void);\nint main(void){printf("%%d\\n", seven());return 0;}\n' > "$work/both/main.c"
printf 'cmake_minimum_required(VERSION 3.16)\nproject(both C)\nadd_library(seven SHARED seven.c)\nadd_executable(main main.c)\ntarget_link_libraries(main seven)\ninstall(TARGETS main seven RUNTIME DESTINATION bin LIBRARY DESTINATION lib)\n' > "$work/both/CMakeLists.txt"
command -v ninja > /dev/null || echo "SKIP ninja: this computer has none"
for with in Ninja "Unix Makefiles"; do
  command -v ninja > /dev/null || [ "$with" != Ninja ] || continue
  ok "CMake installs a program and its shared library, $with" bash -c 'rm -rf "$0/both/out" "$0/both/to"; cmake -G "$2" -S "$0/both" -B "$0/both/out" -DCMAKE_TOOLCHAIN_FILE="$1/share/orivon.cmake" -DORIVON_BUILD=pic -DCMAKE_INSTALL_PREFIX="$0/both/to" && cmake --build "$0/both/out" && cmake --install "$0/both/out" && [ -f "$0/both/to/bin/main" ] && [ -f "$0/both/to/lib/libseven.so" ]' "$work" "$kit" "$with"
done
cat > "$work/check/CMakeLists.txt" <<'END'
cmake_minimum_required(VERSION 3.16)
project(check C)
include(CheckCSourceRuns)
check_c_source_runs("#include <sys/wait.h>\n#include <unistd.h>\nint main(void){int s=1;pid_t p=fork();if(p==0)_exit(0);waitpid(p,&s,0);return s!=0;}" FORK_WORKS)
if(NOT FORK_WORKS)
  message(FATAL_ERROR "the check says fork does not work")
endif()
END
ok "a CMake check that forks runs" cmake -S "$work/check" -B "$work/check/out" -DCMAKE_TOOLCHAIN_FILE="$kit/share/orivon.cmake" -DORIVON_BUILD=fork
exit $failed
