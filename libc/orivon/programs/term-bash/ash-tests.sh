# BusyBox's shell tests (shell/ash_test), each .tests file with its .right, run by one shell on this computer's Linux in the
# sandbox of libc/test.sh and then, for those that pass there, on the host. After ash.sh (which fetches the tests), dash.sh
# for dash, and ../term/{coreutils,sed,grep,diffutils,gawk,findutils}.sh for the commands a test calls.
#   ash-tests.sh ash|dash [part of a test's path]...
# Prints "FAIL module/name" for one that passes on Linux and not here (its output is kept), and a count.
. "$(dirname "$0")/../term/common.sh"
set +e
: "${SHIM:?SHIM names a checkout of orivon-shim}"
shell=${1:?ash-tests.sh ash|dash}; shift
work=$OUT/ash-tests-$shell
rm -rf "$work"; mkdir -p "$work/root/bin" "$work/root/tmp" "$work/root/etc" "$work/root/root" "$work/root/tests" "$work/out"
cp -r "$OUT/src/busybox-1.36.1/shell/ash_test" "$work/sb"
cp -r "$work/sb" "$work/root/t"
for p in recho zecho printenv; do
  cc -w -O1 "$work/sb/$p.c" -o "$work/sb/$p"
  (KIND=wasm; wasm_env; WASIXCC_RUN_WASM_OPT=yes $CC -O1 -w "$work/sb/$p.c" -o "$work/root/tests/$p")
done
case $shell in ash) linux=$OUT/ash-linux/ash built=$OUT/ash-wasm/ash ;; *) linux=$OUT/$shell-linux/src/$shell built=$OUT/$shell-wasm/src/$shell ;; esac
cp "$OUT"/bin-wasm/* "$work/root/bin/"; rm -f "$work/root/bin/recho" "$work/root/bin/zecho"
cp "$built" "$work/root/bin/$shell"; cp "$built" "$work/root/bin/sh"
# The tests name their shell through THIS_SH, and some through PATH.
cp "$linux" "$work/sb/$shell"; ln -s "$shell" "$work/sb/sh"
[ "$(id -u)" != 0 ] || chown -R orv "$work"
export ROOT work shell SHIM
one () {
  local t=$1 m=${1%/*} n=${1##*/} out=$work/out/${1/\//_}
  TEST_ENV="THIS_SH=$work/sb/$shell PATH=$work/sb:/usr/bin:/bin" timeout -k 5 60 bash "$ROOT/libc/test.sh" --run "$work/sb" \
    sh -c "cd $m && ./../$shell ./$n.tests 2>&1" < /dev/null > "$out.linux" 2> /dev/null
  cmp -s "$out.linux" "$work/sb/$m/$n.right" || { echo "LINUX $t"; return; }
  # A file a site ships has no mode until a program gives it one.
  timeout -k 5 90 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/root" --env THIS_SH=/bin/$shell --env PATH=/tests:/bin \
    --env TMPDIR=/tmp --env HOME=/root --env USER="$(id -un)" --cwd "/t/$m" "$work/root/bin/$shell" -c "chmod +x ./* 2>/dev/null; exec /bin/$shell ./$n.tests 2>&1" < /dev/null > "$out.host" 2>&1
  local st=$?
  if cmp -s "$out.host" "$work/sb/$m/$n.right"; then echo "PASS $t"; rm "$out.linux" "$out.host"; else echo "FAIL $t (status $st)"; fi
}
export -f one
(cd "$work/sb" && ls */*.tests | sed 's/\.tests$//') | { [ $# = 0 ] && cat || grep -F -f <(printf '%s\n' "$@"); } | xargs -P "$JOBS" -I{} bash -c 'one {}' | tee "$work/results"
echo "RESULT $shell ash_test: $(grep -c ^PASS "$work/results") of $(grep -c -E '^(PASS|FAIL)' "$work/results") that pass on Linux pass here ($(grep -c ^LINUX "$work/results") do not pass on Linux)"
