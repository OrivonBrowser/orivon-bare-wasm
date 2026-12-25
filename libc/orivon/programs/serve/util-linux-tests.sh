#!/bin/bash
# util-linux-tests.sh [folder of tests/ts...]: util-linux's own test scripts that need no root and no block device, on this
# computer's Linux in the sandbox of libc/test.sh and then on the host. After util-linux.sh fetch linux host,
# programs/term/{bash,coreutils,sed,grep,diffutils,gawk,findutils}.sh.
# A script passes where it ends with 0 and prints OK and no FAILED. Prints "FAIL folder/name" for one that passes on Linux
# alone, and the count.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../../.." && pwd)
: "${SHIM:?SHIM names a checkout of orivon-shim}"
CACHE=${PROGRAMS_CACHE:-$ROOT/build/programs}
work=$CACHE/util-linux-tests
rm -rf "$work"; mkdir -p "$work/out"
for side in linux host; do [ -f "$CACHE/util-linux/$side/test_md5" ] || (cd "$CACHE/util-linux/$side" && {
  if [ $side = linux ]; then make -s -k -j2 check-programs; else . "$HERE/lib.sh"; KIND=fork; wasm_env; make -s -k -j2 check-programs CC="$CC"; fi; }) > "$work/$side-helpers.log" 2>&1; done
[ $# -gt 0 ] || set -- cal col colcrt colrm column getopt hexdump isosize kill look md5 sha1 misc namei paths rename script uuid ul bitops blkid lib lsblk lscpu lslocks
[ "$(id -u)" != 0 ] || chown -R orv "$work" "$CACHE/util-linux/linux"
one () {
  local t=$1 n=${1//\//_} src=$CACHE/util-linux/linux
  local out=$work/out/$n l=$CACHE/util-linux/linux h=$work/root-$n
  timeout -k 5 120 bash "$ROOT/libc/test.sh" --run "$l" bash -c "bash tests/ts/$t --srcdir=$l --builddir=$l" < /dev/null > "$out.linux" 2>&1
  if [ $? != 0 ] || grep -q 'FAILED\|SKIPPED' "$out.linux"; then echo "LINUX $t"; return; fi
  mkdir -p "$h$CACHE/util-linux/host" "$h/bin" "$h/tmp" "$h/etc" "$h/root" "$h/dev"
  local b=$h$CACHE/util-linux/host
  cp -r "$CACHE/util-linux/host/tests" "$b/"; cp "$CACHE/util-linux/host/config.h" "$b/"
  cp "$CACHE"/bin-wasm/* "$h/bin/"; cp "$CACHE/bash-wasm/bash" "$h/bin/bash"; cp "$CACHE/bash-wasm/bash" "$h/bin/sh"
  # Only the programs the script names, and the helpers: every file of the folder is read when a program starts.
  local v p
  for v in $(grep -o 'TS_\(CMD\|HELPER\)_[A-Z0-9_]*' "$CACHE/util-linux/host/tests/ts/$t" | sort -u); do
    p=$(sed -n "s/^$v=.*\${ts_[a-z]*dir}\([A-Za-z0-9_.-]*\).*/\1/p" "$CACHE/util-linux/host/tests/commands.sh" | head -1)
    [ -n "$p" ] && [ -f "$CACHE/util-linux/host/$p" ] && cp "$CACHE/util-linux/host/$p" "$b/$p"
  done
  timeout -k 5 200 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$h" --env PATH=/bin --env HOME=/root --env TMPDIR=/tmp --env USER="$(id -un)" \
    --cwd "$CACHE/util-linux/host" "$h/bin/bash" -c "bash tests/ts/$t --srcdir=$CACHE/util-linux/host --builddir=$CACHE/util-linux/host" < /dev/null > "$out.host" 2>&1
  if [ $? != 0 ] || grep -q 'FAILED' "$out.host"; then echo "FAIL $t"; else grep -q SKIPPED "$out.host" && echo "SKIP $t" || echo "PASS $t"; rm -rf "$h"; fi
}
export -f one
export ROOT CACHE work SHIM
for d; do for f in "$CACHE/util-linux/linux/tests/ts/$d"/*; do [ -f "$f" ] && [ -x "$f" ] && echo "$d/${f##*/}"; done; done |
  xargs -P "${JOBS:-2}" -I{} bash -c 'one {}' | tee "$work/results"
echo "RESULT util-linux tests: $(grep -c ^PASS "$work/results") of $(grep -c -E '^(PASS|FAIL|SKIP)' "$work/results") that pass on Linux pass on the host"
