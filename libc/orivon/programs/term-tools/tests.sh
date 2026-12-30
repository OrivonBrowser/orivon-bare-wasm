#!/bin/bash
# tests.sh <program> <linux|host> [test...]: the program's own automake tests, one at a time, on this computer's Linux in
# the sandbox of libc/test.sh, or wholly inside the host: bash, the tools they call and the program under test are all
# WebAssembly, in a folder that holds the source and the build at the paths they have here. Build the recipes first (and
# ../term/ncurses.sh, bash.sh for the host). Results, a line a test, in $OUT/results/<program>.<side>; the output of each
# in $OUT/results/<program>.<side>.d/. A test already listed is not run again. JOBS at a time, TEST_SECONDS each.
. "$(dirname "$0")/../term/common.sh"
set +e
: "${SHIM:?SHIM names a checkout of orivon-shim}"
name=$1 side=$2; shift 2
case $name in grep|diffutils|gzip|xz|tar) sub=tests ;; gawk) sub=test ;; m4) sub=checks ;; *) sub=. ;; esac
case $name in tar) src=$OUT/src/tar-1.35+dfsg ;; *) src=$(ls -d "$OUT"/src/"$name"-[0-9]*/ | head -1); src=${src%/} ;; esac
KIND=linux; [ $side = linux ] || KIND=wasm
build=$OUT/$name-$KIND
results=$OUT/results; logs=$results/$name.$side.d
mkdir -p "$logs" "$OUT/run"; chmod 755 "$results" "$logs" "$OUT/run"
touch "$results/$name.$side"

# The C programs some tests are.
case $name in tar) checkers="genfile checkseekhole ckmtime" ;; *) checkers="check TESTS=" ;; esac
case $name in xz|findutils|diffutils|tar)
  if [ $side = linux ]; then (cd "$build/$sub" && make -s -j2 $checkers < /dev/null > "$logs/check-build.log" 2>&1)
  else (wasm_env; cd "$build/$sub" && WASIXCC_RUN_WASM_OPT=yes make -s -j2 $checkers < /dev/null > "$logs/check-build.log" 2>&1); fi ;;
esac
# What `make check` would give each test: its environment and the list of tests.
spy=$OUT/run/$name-$side.mk envfile=$OUT/run/$name-$side.env
printf 'orivon-env: ; @$(TESTS_ENVIRONMENT) $(AM_TESTS_ENVIRONMENT) /usr/bin/env -0 > %s\norivon-tests: ; @echo $(TESTS)\norivon-logc: ; @echo $(SH_LOG_COMPILER)\n' "$envfile" > "$spy"
# patch's build here has no Makefile for its tests, which ask for abs_top_builddir alone.
if [ $name = patch ]; then printf 'srcdir=%s\0abs_top_builddir=%s\0' "$src/tests" "$build" > "$envfile"; else
(cd "$build/$sub" && env -i PATH=/usr/bin:/bin HOME=/tmp LC_ALL=C SHELL=/bin/sh make -s -f Makefile -f "$spy" orivon-env 9>&2 < /dev/null > /dev/null); fi
[ -s "$envfile" ] || { echo "$name: no test environment"; exit 1; }
exports=$OUT/run/$name-$side.exports
: > "$exports"
while IFS= read -r -d '' pair; do
  key=${pair%%=*}
  case $key in _|PWD|SHLVL|OLDPWD|HOME|TMPDIR|MAKE*|MFLAGS|BASH_FUNC_*|LC_ALL) continue ;; esac
  printf 'export %s=%q\n' "$key" "${pair#*=}" >> "$exports"
done < "$envfile"
# TAB=1 with SHIM a tab runner's shim: each slot keeps to one tab, whose files are copied there once (prime) and then kept.
# Three keep their tests their own way: tar in one autotest script (a group a test), gawk as make targets (the commands
# of one are its test, which leaves _<name> behind when it fails), m4 as files check-them reads.
list () {
  case $name in
    tar) seq 1 "$(cd "$build/tests" && bash "$src/tests/testsuite" -C "$build/tests" -l | grep -c '^ *[0-9]*: ')" ;;
    gawk) printf 'x: ; @echo $(BASIC_TESTS) $(UNIX_TESTS) $(GAWK_EXT_TESTS)\n' > "$OUT/run/gawk-list.mk"; make -s -C "$build/test" -f Makefile -f "$OUT/run/gawk-list.mk" x ;;
    m4) (cd "$src/checks" && ls [0-9]*) ;;
    patch) sed -n '/^TESTS =/,/^$/p' "$src/tests/Makefile.am" | tr -d '\\' | sed 's/^TESTS =//' ;;
    *) cd "$build/$sub" && make -s -f Makefile -f "$spy" orivon-tests 2> /dev/null ;;
  esac
}
[ $# -gt 0 ] || set -- $(list)

# one <test> <slot>: prints "<status> <test>".
one () {
  local t=$1 slot=$2 srcdir log status script work
  case $t in *.log) return ;; esac
  srcdir=$src; [ "$sub" = . ] || srcdir=$src/$sub
  [ $name != patch ] || srcdir=$src/tests
  log=$logs/${t//\//_}.log
  local body
  case $name in
    tar) body="bash $src/tests/testsuite -C $build/tests $t && ! grep -q 'tests\? w[a-z]* skipped\|test was skipped' testsuite.log || { grep -q 'was skipped' testsuite.log && exit 77; exit 1; }" ;;
    gawk) body=$(make -s -n -C "$build/test" "$t" 2> /dev/null); [ -n "$body" ] || { echo "99 $t"; return; }
      body="rm -f _$t; $body"$'\n'"test ! -e _$t" ;;
    # check-them names its folder by its own number, which two sandboxes share, so each has a folder of its own.
    m4) body="export PATH=$build/src:\$PATH; cd $([ $side = linux ] && echo "$OUT/run/$name-linux-$slot" || echo /tmp) && bash $src/checks/check-them -I $src/examples $src/checks/$t" ;;
    *) local file=$srcdir/$t
      [ -f "$file" ] || file=$build/$sub/$t
      [ -f "$file" ] || { echo "99 $t"; return; }
      case $t in *.pl|*.xpl) echo "77 $t"; echo "perl, which neither side runs here" > "$log"; return ;; esac
      local head run=bash; head=$(head -c 120 "$file" | head -1 | tr -d '\0')
      case $head in ?ELF*|?asm*|asm*) run= ;; esac
      case $head in \#!*perl*) echo "77 $t"; echo "perl" > "$log"; return ;; esac
      body="exec $run $file 9>&2"
      # patch's tests name their folder by their process number, which repeats from one sandbox to the next.
      [ $name != patch ] || body="rm -rf tests/tmp.*; $body" ;;
  esac
  if [ $side = linux ]; then work=$OUT/run/$name-linux-$slot; else work=$OUT/run/$name-root-$slot; fi
  printf '%s\n' "$body" > "$OUT/run/$name-$side-$slot.body"
  if [ $side = linux ]; then
    mkdir -p "$work"
    chmod a+r "$OUT/run/$name-$side-$slot.body"
    TEST_ENV= timeout -k 5 $((${TEST_SECONDS:-120} + 10)) bash "$ROOT/libc/test.sh" --run "$work" bash -c \
      ". $exports; export LC_ALL=C srcdir=$srcdir; cd $build/$sub && exec timeout -k 5 ${TEST_SECONDS:-120} bash $OUT/run/$name-$side-$slot.body 9>&2" > "$log" 2>&1
    status=$?
  else
    # The host answers /usr/bin with utilities of its own, so the path leads to the ones built here first.
    { printf '. /orivon.exports; export PATH=${PATH//\\/usr\\/bin/\\/bin}; export HOME=/tmp TMPDIR=/tmp LC_ALL=C srcdir=%s; cd %s\n' "$srcdir" "$build/$sub"
      printf '%s\n' "$body"; } > "$work/orivon.run"
    watched "$log" "$work"; status=$?
  fi
  echo "$status $t"
}
# The host's run, ended at its time or at 2 GB.
watched () {
  local log=$1 work=$2 pid rss
  # In a tab (SHIM=$KIT/tab/shim) each slot keeps to one tab, whose files are copied once: see prime.
  local script=(/orivon.run)
  if [ -n "${TAB:-}" ]; then
    local -x TAB_SLOT=$((${work##*-} + 1)) TAB_KEEP=1 TAB_SECONDS=${TEST_SECONDS:-120}
    script=(-c "$(cat "$work/orivon.run")")
  fi
  timeout -k 5 $((${TEST_SECONDS:-120} * 2)) node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work" --env PATH=/bin --env HOME=/tmp \
    --path /bin/bash --argv0 bash "$work/bin/bash" "${script[@]}" < /dev/null > "$log" 2>&1 &
  pid=$!
  while kill -0 $pid 2> /dev/null; do
    sleep 1
    rss=$(ps -o rss= --ppid $pid 2> /dev/null | sort -rn | head -1)
    [ "${rss:-0}" -lt 2097152 ] || { echo "orivon: stopped at 2 GB" >> "$log"; kill -TERM $pid; sleep 2; pkill -KILL -P $pid; }
  done
  wait $pid
}

prepare_root () {
  local root=$OUT/run/$name-root-$1 p
  [ -f "$root/.ready" ] && return
  rm -rf "$root"; mkdir -p "$root/bin" "$root/tmp" "$root/etc" "$root$OUT/src"
  # Every file of the folder is read when a program starts, so it holds no more than a test can read.
  for p in "$OUT"/bin-wasm/*; do [ $name = coreutils ] && [ -x "$build/src/$(basename "$p")" ] || cp "$p" "$root/bin/"; done
  cp "$OUT/bash-wasm/bash" "$root/bin/bash"; cp "$OUT/bash-wasm/bash" "$root/bin/sh"
  for p in awk mawk nawk; do cp "$OUT/bin-wasm/gawk" "$root/bin/$p"; done
  rsync -a --copy-links --exclude='*.o' --exclude='*.a' --exclude='.deps' --exclude='*.log' "$build" "$root$OUT/"
  rsync -a --copy-links --exclude='*.c' --exclude='*.po' --exclude='*.gmo' --exclude=/man --exclude=/po --exclude=/doc "$src" "$root$OUT/src/"
  cp "$exports" "$root/orivon.exports"
  touch "$root/.ready"
}
prime () {
  printf 'true\n' > "$OUT/run/$name-root-$1/orivon.run"
  TAB_SLOT=$(($1 + 1)) node "$SHIM/scripts/wasix-run.mjs" --dir "$OUT/run/$name-root-$1" --path /bin/bash --argv0 bash "$OUT/run/$name-root-$1/bin/bash" /orivon.run < /dev/null
}
JOBS=${JOBS:-2}
todo=(); for t; do grep -q " $t\$" "$results/$name.$side" || todo+=("$t"); done
[ $side = linux ] || for ((s = 0; s < JOBS; s++)); do prepare_root $s; [ -z "${TAB:-}" ] || prime $s; done
[ $side = linux ] && { mkdir -p "$OUT/run"; [ "$(id -u)" != 0 ] || chown -R orv "$build" "$OUT/run"; }
for ((s = 0; s < JOBS; s++)); do
  (for ((i = s; i < ${#todo[@]}; i += JOBS)); do
     [ -z "${STOP_AT:-}" ] || [ "$(date +%s)" -lt "$STOP_AT" ] || break
     one "${todo[$i]}" $s >> "$results/$name.$side"
   done) &
done
wait
awk '{ n[$1 == 0 ? "pass" : $1 == 77 ? "skip" : "fail"]++ } END { printf "%d pass, %d fail, %d skip\n", n["pass"], n["fail"], n["skip"] }' "$results/$name.$side" | sed "s/^/RESULT $name $side: /"
if [ -s "$results/$name.linux" ] && [ $side = host ]; then
  awk 'NR == FNR { if ($1 == 0) ok[$2] = 1; next } ($2 in ok) { all++; if ($1 == 0) same++; else if ($1 == 77) skip++ } END { printf "RESULT '"$name"': %d of the %d that pass on Linux pass on the host (%d skip there)\n", same, all, skip }' \
    "$results/$name.linux" "$results/$name.host"
fi
