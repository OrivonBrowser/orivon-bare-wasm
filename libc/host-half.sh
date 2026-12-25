#!/bin/bash
# test.sh [--record] [--linux] [area | area/name]...: the C tests of libc/orivon/<area>/tests/, all of them without a name.
# Each is built by this computer's own compiler and run on Linux, then built with our C library and run on the host, and both must
# print the same and end with the same status. What Linux printed is kept beside the test as <name>.expected, so a test proves that a
# program behaves here as on Linux. --record writes that file from Linux; --linux stops after the Linux half.
# The first comment lines of a test may say:
#   // build: fork | eh | pic      the build it needs (eh). fork: asyncify, the one with fork and vfork
#   // flags: <compiler flags>     for both compilers
#   // args: <arguments>           what it is started with
#   // env: <NAME=value>           in its environment, on Linux and on the host (one a line)
#   // lib: <name>...              shared libraries beside it, <name>.so from the same source with -DLIB_<name> (build: pic)
#   // host: <wasix-run options>   such as --tty, --serve <folder beside the test>
#   // linux: no, <reason>         cannot run on this computer: <name>.expected is then written by hand
#   // limit: <seconds>            30 by default
#
# test.sh --suite <name> [part of a program's name]...: a public suite, listed in libc/suites/<name>.list and fetched into
# build/suites/<name>. It keeps no .expected: each program runs on Linux inside the same sandbox, and of those that end with status 0
# there it counts which end with 0 on the host. A list line is "url <archive>", "root <folder inside>", or a glob of programs followed
# by +<source linked in>, so=<source of a shared library beside it> and compiler flags; a later line adds to an earlier one for the
# same program, and "!<glob>" leaves programs out. The build (eh, fork, pic) follows from what the source calls.
# Needs scripts/env.sh sourced, the sysroots of libc/dev.sh, and SHIM, a checkout of orivon-shim. JOBS tests run at a time (4).
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); : "${SHIM:?SHIM names a checkout of orivon-shim}"
export ROOT SHIM RECORD=no LINUX=no OUT=$ROOT/build/orivon-tests
SUITE=
while [[ "${1:-}" == --* ]]; do case $1 in --record) RECORD=yes ;; --linux) LINUX=yes ;; --suite) SUITE=${2:?--suite names a list of libc/suites}; shift ;; *) echo "unknown $1" >&2; exit 64 ;; esac; shift; done
one () {
  umask 022
  local c=$1 name area work kind flags args host limit exp; name=$(basename "$c" .c); area=$(basename "$(dirname "$(dirname "$c")")"); exp=${c%.c}.expected
  work=$OUT/$area-$name; rm -rf "$work"; mkdir -p "$work/linux" "$work/host"; chmod -R a+rwX "$work"
  say () { sed -n "1,20s,^// $1: *,,p" "$c" | head -1; }
  kind=$(say build); flags=$(say flags); args=$(say args); host=$(say host); limit=$(say limit); limit=${limit:-30}
  case no in no*) ;; *)
    for lib in $(say lib); do cc -D_GNU_SOURCE -O1 -w -shared -fPIC -DLIB_$lib "$c" -o "$work/linux/$lib.so" > "$work/linux-build.log" 2>&1 || { echo "FAIL $area/$name: this computer's compiler refuses $lib.so"; return 1; }; done
    # shellcheck disable=SC2086
    cc -D_GNU_SOURCE -O1 -w "$c" -o "$work/linux-program" $flags $([ -z "$(say lib)" ] || echo -rdynamic) -lpthread -lrt -lutil -ldl -lresolv -lm > "$work/linux-build.log" 2>&1 || { echo "FAIL $area/$name: this computer's compiler refuses it"; head -5 "$work/linux-build.log"; return 1; }
    [ "$(id -u)" != 0 ] || chown -R orv "$work"
    # Never outside the sandbox: a test that signals every process or a group would reach all of this user's.
    # shellcheck disable=SC2086
    (cd "$work/linux" && TEST_ENV=$(say env) $SANDBOX bash -c 'limit=$1; shift; timeout "$limit" env $TEST_ENV ../linux-program "$@"; echo "exit $?"' test "$limit" $args < /dev/null) > "$work/linux.out" 2> "$work/linux.err"
    [ $RECORD = yes ] && cp "$work/linux.out" "$exp"
    cmp -s "$work/linux.out" "$exp" || { echo "FAIL $area/$name: Linux itself prints something else than $name.expected"; diff "$exp" "$work/linux.out" | head -10; return 1; } ;;
  esac
  [ $LINUX = yes ] && { echo "PASS $area/$name (Linux)"; return 0; }
  case $kind in fork) set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes ;; pic) set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes ;; *) set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no ;; esac
  for lib in $(say lib); do env "$@" WASIXCC_SYSROOT_PREFIX="$ROOT/build/sysroots" wasixcc -D_GNU_SOURCE -O1 -w -shared -DLIB_$lib "$c" -o "$work/host/$lib.so" > "$work/build.log" 2>&1 || { echo "FAIL $area/$name: $lib.so does not build"; grep -m6 -E 'error|undefined' "$work/build.log" | cut -c1-220; return 1; }; done
  [ -z "$(say lib)" ] || flags="$flags -Wl,-pie"
  # shellcheck disable=SC2086
  env "$@" WASIXCC_SYSROOT_PREFIX="$ROOT/build/sysroots" wasixcc -D_GNU_SOURCE -O1 -w "$c" -o "$work/program.wasm" $flags > "$work/build.log" 2>&1 || { echo "FAIL $area/$name: does not build"; grep -m6 -E 'error|undefined' "$work/build.log" | cut -c1-220; return 1; }
  # shellcheck disable=SC2086
  (cd "$(dirname "$c")" && timeout -k 5 "$limit" node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/host" $(say env | sed 's/^/--env /') $host "$work/program.wasm" $args < /dev/null; echo "exit $?") > "$work/host.out" 2> "$work/host.err"
  if cmp -s "$work/host.out" "$exp"; then echo "PASS $area/$name"; return 0; fi
  echo "FAIL $area/$name: < Linux, > host"; diff "$exp" "$work/host.out" | head -14 | cut -c1-200; grep -v '^ *at ' "$work/host.err" | head -4 | cut -c1-240; return 1
}
export -f one
# The Linux half runs with its own process numbers and System V objects, as an ordinary user: what it signals or leaves behind stays there.
if [ "$(id -u)" = 0 ]; then
  id orv > /dev/null 2>&1 || { echo "as root, the Linux half needs an ordinary user named orv" >&2; exit 1; }
  if unshare -pif --mount-proc true 2> /dev/null; then SANDBOX="unshare -pif --mount-proc runuser -u orv --"; else SANDBOX="runuser -u orv --"; fi
elif unshare -Upif --map-current-user --mount-proc true 2> /dev/null; then SANDBOX="unshare -Upif --map-current-user --mount-proc"
else echo "this computer allows no process namespace (unshare), so the Linux half is not run here: use a machine of its own" >&2; exit 1; fi
export SANDBOX

# The programs of a list, one a line: id, sources, shared library sources, flags, separated by ";".
suite_programs () {
  local list=$1 root=$2 glob rest word file extra libs flags s l f
  declare -A at
  while read -r glob rest; do
    case $glob in ''|'#'*|url|root) continue ;; '!'*) for file in $root/${glob#!}; do unset "at[${file#$root/}]"; done; continue ;; esac
    extra= libs= flags=
    for word in $rest; do case $word in +*) extra="$extra ${word#+}" ;; so=*) libs="$libs ${word#so=}" ;; *) flags="$flags $word" ;; esac; done
    for file in $root/$glob; do [ -f "$file" ] && { word=${file#$root/}; at[$word]="${at[$word]:-$word;;}"; IFS=';' read -r s l f <<< "${at[$word]}"; at[$word]="$s$extra;$l$libs;$f$flags"; }; done
  done < "$list"
  for file in "${!at[@]}"; do echo "${file%.c};${at[$file]}"; done | sort
}
suite_one () {
  umask 022
  local id sources libs flags work lib so kind calls pie= limit=40 status
  IFS=';' read -r id sources libs flags <<< "$1"
  work=$OUT/suite-$SUITE/${id//\//-}; rm -rf "$work"; mkdir -p "$work/linux" "$work/host"
  cd "$SUITE_ROOT" || return 1
  flags="$flags -I$(dirname "$id")"
  # shellcheck disable=SC2086
  { for lib in $libs; do so=$(basename "$lib" .c).so; cc -O1 -w -shared -fPIC $flags "$lib" -o "$work/$so" && cp "$work/$so" "$work/linux/$so" || false; done &&
    cc -O1 -w $sources -o "$work/linux-program" $flags -lpthread -lrt -lutil -ldl -lresolv -lm -lcrypt; } > "$work/linux-build.log" 2>&1 || { echo "LINUX $id does not build"; return 0; }
  [ "$(id -u)" != 0 ] || chown -R orv "$work"
  # shellcheck disable=SC2086
  (cd "$work/linux" && $SANDBOX bash -c 'timeout -k 5 "$1" ../linux-program; echo "exit $?"' test "$limit" < /dev/null) > "$work/linux.out" 2> "$work/linux.err"
  status=$(tail -1 "$work/linux.out"); [ "$status" = "exit 0" ] || { echo "LINUX $id $status"; return 0; }
  [ $LINUX = yes ] && { echo "PASS $id"; return 0; }
  # shellcheck disable=SC2086
  calls=$(cat $sources $libs)
  if [ -n "$libs" ] || grep -qw dlopen <<< "$calls"; then kind=pic; set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes; [ -z "$libs" ] || pie=-Wl,-pie
  elif grep -qwE 'fork|vfork|daemon|forkpty|popen|system' <<< "$calls"; then kind=fork; set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes
  else kind=eh; set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no; fi
  # shellcheck disable=SC2086
  { for lib in $libs; do env "$@" WASIXCC_SYSROOT_PREFIX="$ROOT/build/sysroots" wasixcc -O1 -w -shared $flags "$lib" -o "$work/host/$(basename "$lib" .c).so" || false; done &&
    env "$@" WASIXCC_SYSROOT_PREFIX="$ROOT/build/sysroots" wasixcc -O1 -w $sources -o "$work/program.wasm" $flags $pie; } > "$work/build.log" 2>&1 ||
    { echo "FAIL $id build ($kind): $(grep -m1 -E 'undefined symbol|error:' "$work/build.log" | sed 's/.*\(undefined symbol\|error:\)/\1/' | cut -c1-120)"; return 0; }
  (cd "$work" && timeout -k 5 "$limit" node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/host" program.wasm < /dev/null; echo "exit $?") > "$work/host.out" 2> "$work/host.err"
  status=$(tail -1 "$work/host.out")
  if [ "$status" = "exit 0" ]; then echo "PASS $id"; rm -f "$work/program.wasm"; return 0; fi
  echo "FAIL $id run $status: $(cat "$work/host.out" "$work/host.err" | grep -v -E '^ *at |^exit ' | grep -m1 . | cut -c1-140)"
}
export -f suite_one
if [ -n "$SUITE" ]; then
  list=$ROOT/libc/suites/$SUITE.list; [ -f "$list" ] || { echo "no list $list"; exit 1; }
  # A suite signals whatever it can see, so it runs only where the sandbox has process numbers of its own.
  case $SANDBOX in unshare*) ;; *) echo "a suite needs a process namespace (unshare), and this computer allows none" >&2; exit 1 ;; esac
  from=$ROOT/build/suites/$SUITE
  if [ ! -f "$from/.fetched" ]; then
    rm -rf "$from"; mkdir -p "$from"
    curl -fsSL "$(awk '$1=="url"{print $2}' "$list")" | tar xz --strip-components=1 -C "$from" && touch "$from/.fetched" || { echo "cannot fetch $SUITE"; exit 1; }
  fi
  export SUITE SUITE_ROOT=$from/$(awk '$1=="root"{print $2}' "$list")
  chmod a+rx "$ROOT/build" 2> /dev/null; mkdir -p "$OUT/suite-$SUITE"
  programs=$(suite_programs "$list" "$SUITE_ROOT")
  [ $# = 0 ] || programs=$(grep -F -f <(printf '%s\n' "$@") <<< "$programs")
  log=$OUT/suite-$SUITE.log
  tr '\n' '\0' <<< "$programs" | xargs -0 -P "${JOBS:-4}" -I{} bash -c 'suite_one "$1"' suite {} > "$log"
  pass=$(grep -c '^PASS' "$log"); fail=$(grep -c '^FAIL' "$log")
  echo "RESULT $SUITE: $pass of $((pass + fail)) that pass on this computer's Linux pass here ($(grep -c '^LINUX' "$log") do not pass on Linux); $log"
  exit 0
fi
[ $# = 0 ] && set -- $(cd "$ROOT/libc/orivon" && ls -d */ | tr -d /)
list=$(for want in "$@"; do case $want in */*) echo "$ROOT/libc/orivon/${want%%/*}/tests/${want#*/}.c" ;; *) ls "$ROOT/libc/orivon/$want/tests/"*.c 2>/dev/null ;; esac; done)
[ -n "$list" ] || { echo "no test of: $*"; exit 1; }
echo "$list" | xargs -P "${JOBS:-4}" -I{} bash -c 'one {}' | tee "$OUT.log" 2>/dev/null
pass=$(grep -c '^PASS' "$OUT.log"); fail=$(grep -c '^FAIL' "$OUT.log"); echo "RESULT $([ "$fail" = 0 ] && [ "$pass" -gt 0 ] && echo PASS || echo FAIL): $pass passed, $fail failed"
[ "$fail" = 0 ] && [ "$pass" -gt 0 ]
