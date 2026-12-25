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

command -v cmake > /dev/null || { echo "SKIP cmake: this computer has none"; exit $failed; }
mkdir -p "$work/app" "$work/check"
cp "$work/forks.c" "$work/app/"
printf 'cmake_minimum_required(VERSION 3.16)\nproject(app C)\nadd_executable(app forks.c)\n' > "$work/app/CMakeLists.txt"
ok "CMake with flags of its own keeps the build" bash -c 'cmake -S "$0/app" -B "$0/app/out" -DCMAKE_TOOLCHAIN_FILE="$1/share/orivon.cmake" -DORIVON_BUILD=fork -DCMAKE_C_FLAGS=-O2 && cmake --build "$0/app/out" && wasix-run "$0/app/out/app"' "$work" "$kit"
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
