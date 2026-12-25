# zsh's own tests (Test/*.ztst), each file run by ztst.zsh on this computer's Linux in the sandbox of libc/test.sh and, when it
# ends with status 0 there, on the host. After zsh.sh and ../term/{coreutils,sed,grep,diffutils,gawk,findutils}.sh.
#   zsh-tests.sh [part of a file's name]...
# Prints "PASS name" or "FAIL name" (both outputs are kept in $OUT/zsh-tests/out) and a count.
. "$(dirname "$0")/../term/common.sh"
set +e
: "${SHIM:?SHIM names a checkout of orivon-shim}"
src=$OUT/src/zsh-5.9
work=$OUT/zsh-tests
rm -rf "$work"; mkdir -p "$work/out" "$work/root/bin" "$work/root/tmp" "$work/root/etc" "$work/root/root" "$work/sb"
for d in "$work/sb" "$work/root"; do cp -r "$src/Test" "$src/Functions" "$src/Completion" "$d/"; done
cp "$OUT"/bin-wasm/* "$work/root/bin/"
cp "$OUT/zsh-wasm/Src/zsh" "$work/root/bin/zsh"
[ -e "$work/root/bin/sh" ] || cp "$OUT/bin-wasm/bash" "$work/root/bin/sh"
[ "$(id -u)" != 0 ] || chown -R orv "$work"
export ROOT OUT work SHIM
one () {
  local t=$1 out=$work/out/$1 d=$work/run-$1
  mkdir -p "$d/Src"; cp -r "$work/sb/." "$d/"; cp "$OUT/zsh-linux/Src/zsh" "$d/Src/"; [ "$(id -u)" != 0 ] || chown -R orv "$d"
  TEST_ENV="ZTST_testdir=$d/Test ZTST_srcdir=$d/Test ZTST_exe=$OUT/zsh-linux/Src/zsh TMPPREFIX=$d/zsh" timeout -k 5 100 bash "$ROOT/libc/test.sh" --run "$d" \
    sh -c "cd Test && exec $OUT/zsh-linux/Src/zsh +Z -f ztst.zsh $t.ztst 2>&1" < /dev/null > "$out.linux" 2>&1
  local st=$?
  rm -rf "$d"
  [ $st = 0 ] || { echo "LINUX $t $st"; return; }
  mkdir -p "$d"; cp -al "$work/root/bin" "$work/root/etc" "$d/"; cp -r "$work/root/Test" "$work/root/Functions" "$work/root/Completion" "$d/"; mkdir -p "$d/tmp" "$d/root" "$d/Src"; cp "$work/root/bin/zsh" "$d/Src/"
  timeout -k 5 150 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$d" --env ZTST_testdir=/Test --env ZTST_srcdir=/Test \
    --env ZTST_exe=/bin/zsh --env PATH=/bin --env TMPDIR=/tmp --env TMPPREFIX=/tmp/zsh --env HOME=/root --env USER="$(id -un)" --env LANG=C --cwd /Test \
    "$d/bin/zsh" +Z -f -c 'exec /bin/zsh +Z -f ztst.zsh '"$t.ztst 2>&1" < /dev/null > "$out.host" 2>&1
  st=$?
  rm -rf "$d"
  if [ $st = 0 ]; then echo "PASS $t"; else echo "FAIL $t $st"; fi
}
export -f one
(cd "$src/Test" && ls *.ztst | sed 's/\.ztst$//') | { [ $# = 0 ] && cat || grep -F -f <(printf '%s\n' "$@"); } | xargs -P "$JOBS" -I{} bash -c 'one {}' | tee "$work/results"
echo "RESULT zsh tests: $(grep -c ^PASS "$work/results") of $(grep -c -E '^(PASS|FAIL)' "$work/results") files that pass on Linux pass here ($(grep -c ^LINUX "$work/results") do not pass on Linux)"
