#!/bin/bash
# git-tests.sh [script...]: git's t/ scripts wholly inside the host, one run each: the shell, the tools and git are all
# WebAssembly (../guest-root.sh). With no script, every t/t*.sh. Build git.sh and the tools of ../term/ first (PROG_OUT
# names them, GIT_OUT the folder of git-wasm, PROG_OUT when unset). Results, a line a script, in GIT_RESULTS; a script
# listed there is not run again. JOBS at a time, TEST_SECONDS each.
. "$(dirname "$0")/../guest-root.sh"
PROG_OUT=${PROG_OUT:?PROG_OUT holds the tools and bash}
build=${GIT_OUT:-$PROG_OUT}/git-wasm
results=${GIT_RESULTS:-$PROG_OUT/results/git.host}
logs=$results.d work=${GIT_WORK:-$PROG_OUT/run}
mkdir -p "$logs" "$work"; touch "$results"
[ $# -gt 0 ] || set -- $(cd "$build/t" && ls t[0-9]*.sh)

# The root holds what a script reads and no more: every file of it is read when a program starts.
prepare () {
  local root=$1 copy=$work/git-tree
  [ -f "$root/.ready" ] && return
  guest_root "$root"
  mkdir -p "$root$build"
  rsync -a --copy-links --exclude='*.o' --exclude='*.a' --exclude='.deps' --exclude='*.c' --exclude='*.h' --exclude=/install \
    --exclude=/Documentation --exclude=/po --exclude=/contrib --exclude=/.git --exclude='/t/test-results' --exclude='/t/trash*' "$build/" "$root$build/"
  mkdir -p "$root$build/contrib" && cp -r "$build/contrib/completion" "$root$build/contrib/"
  touch "$root/.ready"
  [ "$(id -u)" != 0 ] || chown -R "${ORIVON_AS:-orv}" "$root"
}
one () {
  local t=$1 root=$2 start status
  grep -q " $t " "$results" && return
  rm -rf "$root/tmp" "$root$build/t/test-results"; mkdir -p "$root/tmp"; [ "$(id -u)" != 0 ] || chown "${ORIVON_AS:-orv}" "$root/tmp"
  start=$(date +%s)
  guest_run "$root" "${TEST_SECONDS:-600}" "$build/t" "GIT_TEST_CHAIN_LINT=0 exec /bin/sh ./$t --root=/tmp/trash --verbose --no-chain-lint" > "$logs/$t.log" 2>&1; status=$?
  # A script that passed and left a daemon behind has passed: the run alone waits for it.
  [ $status != 124 ] || ! grep -aq '^# passed all' "$logs/$t.log" || status=0
  echo "$status $t $(( $(date +%s) - start ))s $(grep -aE '^# (passed|failed)|^1\.\.' "$logs/$t.log" | tr '\n' ' ' | cut -c1-90)" >> "$results"
}
JOBS=${JOBS:-2}
todo=("$@")
for ((s = 0; s < JOBS; s++)); do
  (root=$work/git-root-$s; prepare "$root"
   for ((i = s; i < ${#todo[@]}; i += JOBS)); do
     [ -z "${STOP_AT:-}" ] || [ "$(date +%s)" -lt "$STOP_AT" ] || break
     one "${todo[$i]}" "$root"
   done) &
done
wait
awk '{ n[$1 == 0 ? "pass" : "fail"]++ } END { printf "RESULT git: %d pass, %d fail\n", n["pass"], n["fail"] }' "$results"
