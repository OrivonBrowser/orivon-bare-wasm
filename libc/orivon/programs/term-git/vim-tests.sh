#!/bin/bash
# vim-tests.sh <linux|host> [test_name...]: files of Vim's src/testdir, each on its own with a terminal of 80 by 24: on
# this computer's Linux in the sandbox of libc/test.sh, or wholly inside the host (../guest-root.sh). With no name, every
# second test_*.vim. Build vim.sh, and for the host the tools of ../term/, first (PROG_OUT names the tools, VIM_OUT the
# folder of vim-linux and vim-wasm, PROG_OUT when unset). A line a file in $RESULTS.<side>: 0 is a file whose tests
# all passed. A file already listed is not run again.
. "$(dirname "$0")/../guest-root.sh"
side=$1; shift
PROG_OUT=${PROG_OUT:?PROG_OUT holds the tools and bash}
out=${VIM_OUT:-$PROG_OUT}
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
results=${RESULTS:-$PROG_OUT/results/vim}.$side work=${VIM_WORK:-$PROG_OUT/run}
logs=$results.d; mkdir -p "$logs" "$work"; touch "$results"
kind=linux; [ $side = linux ] || kind=wasm
build=$out/vim-$kind
[ $# -gt 0 ] || set -- $(cd "$build/src/testdir" && ls test_*.vim | awk 'NR % 2 == 1' | sed 's/\.vim$//')
if [ $side = linux ]; then dir=$work/vim-linux; rm -rf "$dir"; cp -a "$build" "$dir"; [ "$(id -u)" != 0 ] || chown -R orv "$dir"
else dir=$work/vim-root; guest_root "$dir" "$build/src:$build/src" "$build/runtime:$build/runtime"; fi
# What `make test_x.res` runs: runtest.vim writes <name>.res when every test of the file passed.
command () {
  echo "export TERM=xterm VIMRUNTIME=../../runtime; rm -f $1.res messages; echo '../vim -f -u unix.vim -U NONE --noplugin --not-a-term' > vimcmd; ../vim -f -u unix.vim -U NONE --noplugin --not-a-term --gui-dialog-file guidialog -S runtest.vim $1.vim --cmd 'au SwapExists * let v:swapchoice = \"e\"' > /dev/null 2>&1; test -f $1.res; s=\$?; cat messages; exit \$s"
}
for t; do
  grep -q " $t " "$results" && continue
  start=$(date +%s)
  if [ $side = linux ]; then
    timeout -k 5 ${TEST_SECONDS:-200} bash "$ROOT/libc/test.sh" --run "$dir" bash -c "cd $dir/src/testdir && export HOME=$dir/home; mkdir -p \$HOME; $(command $t)" > "$logs/$t.log" 2>&1; status=$?
  else
    guest_run "$dir" ${TEST_SECONDS:-400} "$build/src/testdir" "$(command $t)" > "$logs/$t.log" 2>&1; status=$?
  fi
  echo "$status $t $(( $(date +%s) - start ))s" >> "$results"
done
awk '{ n[$1 == 0 ? "pass" : "fail"]++ } END { printf "RESULT vim: %d pass, %d fail\n", n["pass"], n["fail"] }' "$results"
