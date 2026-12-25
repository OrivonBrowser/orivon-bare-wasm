#!/bin/bash
# tmux-tests.sh <linux|host> <regress folder> [script...]: tmux's regression scripts (the folder regress/ of its release,
# from its project's archive), each on its own: on this computer's Linux in the sandbox of libc/test.sh, or wholly inside
# the host (../guest-root.sh). Build tmux.sh, and for the host the tools of ../term/, first (PROG_OUT names the tools,
# TMUX_OUT the folder of tmux-linux and tmux-wasm, PROG_OUT when unset). A line a script in $RESULTS.<side>.
. "$(dirname "$0")/../guest-root.sh"
side=$1 regress=$(cd "$2" && pwd); shift 2
PROG_OUT=${PROG_OUT:?PROG_OUT holds the tools and bash}
out=${TMUX_OUT:-$PROG_OUT}
results=${RESULTS:-$PROG_OUT/results/tmux}.$side work=${TMUX_WORK:-$PROG_OUT/run}
logs=$results.d; mkdir -p "$logs" "$work"; : > "$results"
[ $# -gt 0 ] || set -- $(cd "$regress" && ls *.sh)
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
for t; do
  if [ $side = linux ]; then
    dir=$work/tmux-linux; rm -rf "$dir"; mkdir -p "$dir"; cp -r "$regress/." "$dir/"; [ "$(id -u)" != 0 ] || chown -R orv "$dir"
    timeout -k 5 ${TEST_SECONDS:-120} bash "$ROOT/libc/test.sh" --run "$dir" bash -c "cd $dir && TEST_TMUX=$out/tmux-linux/tmux HOME=$dir sh ./$t" > "$logs/$t.log" 2>&1
  else
    dir=$work/tmux-root; guest_root "$dir" "$regress" "$out/tmux-wasm/tmux:$out/tmux-wasm/tmux.d" > /dev/null
    guest_run "$dir" ${TEST_SECONDS:-200} "$regress" "TEST_TMUX=$out/tmux-wasm/tmux.d/tmux sh ./$t" > "$logs/$t.log" 2>&1
  fi
  status=$?
  echo "$status $t" >> "$results"
done
awk '{ n[$1 == 0 ? "pass" : "fail"]++ } END { printf "RESULT tmux: %d pass, %d fail\n", n["pass"], n["fail"] }' "$results"
