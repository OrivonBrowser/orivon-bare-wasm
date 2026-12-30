#!/bin/bash
# test.sh [--record] [--linux] [area | area/name]...: the C tests of libc/orivon/<area>/tests/, all of them without a name.
# Each is built by this computer's own compiler and run on Linux, then built with our C library and run on the host, and both must
# print the same and end with the same status. What Linux printed is kept beside the test as <name>.expected, so a test proves that a
# program behaves here as on Linux. --record writes that file from Linux; --linux stops after the Linux half.
# test.sh --run <folder> <command>...: runs a command on this computer in the same sandbox, such as a program's own tests, which
# signal process groups and write to HOME: its own process numbers and session, an ordinary user, HOME and TMPDIR in <folder> and
# nothing else of the caller's environment. It starts in <folder>; TEST_ENV="K=V ..." adds to what it sees,
# and TEST_STDIN names a file for its input.
#
# The first comment lines of a test may say:
# A test named *.cpp is C++, built by c++ and wasix++.
#   // build: fork | eh | pic | forkpic
#                                  the build it needs (eh). fork: asyncify, the one with fork and vfork; forkpic: fork and
#                                  shared libraries. TEST_BUILD=<build> builds every test named with that one instead
#   // flags: <compiler flags>     for both compilers
#   // native: <flags>             for this computer's compiler only
#   // wasm: <flags>               for wasixcc only; % in them is include/compat of the sysroot the program is built with
#   // args: <arguments>           what it is started with
#   // env: <NAME=value>           in its environment, on Linux and on the host (one a line)
#   // lib: <name>...              shared libraries beside it, <name>.so from the same source with -DLIB_<name> (build: pic)
#                                  <name>:<other>,<other> is linked with those, named before it, and finds them beside it
#   // linked: <name>...           the libraries of lib: the program itself is linked with; it finds them by its LD_LIBRARY_PATH (env:)
#   // libflags: <linker flags>    for the libraries of lib:, on the host
#   // build-env: <NAME=value>     in the environment of wasixcc (one a line)
#   // host: <wasix-run options>   such as --tty, --serve <folder beside the test>
#   // needs: ids nice ioprio init what the Linux half needs and this computer may lack: then only the host half runs
#   // linux: no, <reason>         cannot run on this computer: <name>.expected is then written by hand
#   // limit: <seconds>            30 by default
#
# On a computer whose kernel is not Linux's own (a virtual machine's cut-down one, see own_kernel) the Linux half still runs, but where it
# prints something else than <name>.expected that is only a NOTE, the host is judged by the recorded file, and --record refuses.
#
# test.sh --sandbox <command>...: the same sandbox with the caller's folder, environment and input, for a script that builds and tests a
# program in steps (libc/orivon/programs/serve/lib.sh).
#
# test.sh --suite <name> [part of a program's name]...: a public suite, listed in libc/suites/<name>.list and fetched into
# build/suites/<name>. It keeps no .expected: each program runs on Linux inside the same sandbox, and of those that end with status 0
# there it counts which end with 0 on the host. A list line is "url <archive>", "root <folder inside>", or a glob of programs followed
# by +<source linked in>, so=<source of a shared library beside it> and compiler flags; a later line adds to an earlier one for the
# same program, "w=<flag>" is a flag for wasixcc alone (% as above), "a=<word>" is an argument the program is run with, "<program>#<tag>"
# is a run of its own, and "!<glob>" leaves programs out. A .cpp source is built as C++.
# "sum <sha256>" is what the archive must hash to; "compare yes" also asks that both print the same. The build (eh, fork, pic) follows from what the source calls, or is what a
# "kind" line says. A suite with a library of its own says "prepare <script>", run once with the source and a folder to build in,
# and "native <flags>" and "wasm <flags>" to link it, where @ is that folder.
# A long suite runs in slices: with SUITE_LOG=<file> the results are added to that file and a program already in it is not run
# again, and SUITE_SECONDS=<n> starts no program after n seconds. KEEP=yes keeps what was built (else only the outputs stay).
# Needs scripts/env.sh sourced, the sysroots of libc/dev.sh, and SHIM, a checkout of orivon-shim. JOBS tests run at a time (4).
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); : "${SHIM:?SHIM names a checkout of orivon-shim}"
export ROOT SHIM RECORD=no LINUX=no OUT=$ROOT/build/orivon-tests
SUITE= RUN=no
# Where a program crashed is told to the console: into host.err, which is not compared.
export ORIVON_WASIX_NOTES=${ORIVON_WASIX_NOTES-1}
while [[ "${1:-}" == --* ]]; do case $1 in
  --record) RECORD=yes ;; --linux) LINUX=yes ;; --suite) SUITE=${2:?--suite names a list of libc/suites}; shift ;;
  --sandbox) RUN=bare; shift; break ;;
  --run) RUN=clean; [ $# -ge 3 ] || { echo "test.sh --run <folder> <command>..." >&2; exit 64; }; FOLDER=$(cd "$2" && pwd) || exit 1; shift 2; break ;;
  *) echo "unknown $1" >&2; exit 64 ;; esac; shift; done
one () {
  umask 022
  local c=$1 name area work kind flags args host limit exp; name=$(basename "${c%.*}"); area=$(basename "$(dirname "$(dirname "$c")")"); exp=${c%.*}.expected
  work=$OUT/$area-$name; rm -rf "$work"; mkdir -p "$work/linux" "$work/host"; chmod -R a+rwX "$work"
  # A .cpp test is C++, for what only C++ can show about a header.
  local hcc=cc wcc=wasixcc; case $c in *.cpp) hcc=c++ wcc=wasix++ ;; esac
  say () { sed -n "1,20s,^// $1: *,,p" "$c" | head -1; }
  kind=${TEST_BUILD:-$(say build)}; flags=$(say flags); native=$(say native); wasm=$(say wasm); args=$(say args); host=$(say host); limit=$(say limit); limit=${limit:-30}
  # What this computer cannot show is judged by the recorded output alone.
  local skip=; for need in $(say needs); do case " $LACKS " in *" $need "*) skip="$skip $need" ;; esac; done
  [ -n "$skip" ] && [ $RECORD = yes ] && { echo "FAIL $area/$name: cannot be recorded on this computer, which lacks:$skip"; return 1; }
  case "$(say linux)$skip" in no*|" "*) ;; *)
    # shellcheck disable=SC2046
    for lib in $(say lib); do with=$(beside $lib) lib=${lib%%:*}; $hcc -D_GNU_SOURCE -O1 -w -shared -fPIC -DLIB_$lib "$c" -o "$work/linux/$lib.so" -L"$work/linux" $with > "$work/linux-build.log" 2>&1 || { echo "FAIL $area/$name: this computer's compiler refuses $lib.so"; return 1; }; done
    # shellcheck disable=SC2086
    $hcc -D_GNU_SOURCE -O1 -w "$c" -o "$work/linux-program" $flags $native $([ -z "$(say lib)" ] || echo -rdynamic) -L"$work/linux" $(for lib in $(say linked); do echo -l:$lib.so; done) -lpthread -lrt -lutil -ldl -lresolv -lm > "$work/linux-build.log" 2>&1 || { echo "FAIL $area/$name: this computer's compiler refuses it"; head -5 "$work/linux-build.log"; return 1; }
    [ "$(id -u)" != 0 ] || chown -R orv "$work"
    # Never outside the sandbox: a test that signals every process or a group would reach all of this user's.
    # shellcheck disable=SC2086
    (cd "$work/linux" && TEST_ENV=$(say env) $SANDBOX bash -c 'limit=$1; shift; timeout -k 5 "$limit" env $TEST_ENV ../linux-program "$@"; echo "exit $?"' test "$limit" $args < /dev/null) > "$work/linux.out" 2> "$work/linux.err"
    [ $RECORD = yes ] && cp "$work/linux.out" "$exp"
    if ! cmp -s "$work/linux.out" "$exp"; then
      if own_kernel; then echo "FAIL $area/$name: Linux itself prints something else than $name.expected"; diff "$exp" "$work/linux.out" | head -10; return 1; fi
      echo "NOTE $area/$name: this machine's kernel differs from Linux"
    fi ;;
  esac
  [ $LINUX = yes ] && { echo "PASS $area/$name (Linux)"; return 0; }
  case $kind in fork) set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes ;; pic) set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes ;; forkpic) set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=yes ;; *) set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no ;; esac
  # shellcheck disable=SC2046
  set -- "$@" $(sed -n '1,20s,^// build-env: *,,p' "$c")
  for lib in $(say lib); do with=$(beside $lib) lib=${lib%%:*}; env "$@" WASIXCC_SYSROOT_PREFIX="$ROOT/build/sysroots" $wcc -D_GNU_SOURCE -O1 -w -shared -DLIB_$lib "$c" -o "$work/host/$lib.so" -L"$work/host" $with $(say libflags) > "$work/build.log" 2>&1 || { echo "FAIL $area/$name: $lib.so does not build"; grep -m6 -E 'error|undefined' "$work/build.log" | cut -c1-220; return 1; }; done
  [ -z "$(say lib)" ] || flags="$flags -Wl,-pie"
  flags="$flags ${wasm//\%/$(compat $kind)} -L$work/host $(for lib in $(say linked); do echo -l:$lib.so; done)"
  # shellcheck disable=SC2086
  env "$@" WASIXCC_SYSROOT_PREFIX="$ROOT/build/sysroots" $wcc -D_GNU_SOURCE -O1 -w "$c" -o "$work/program.wasm" $flags > "$work/build.log" 2>&1 || { echo "FAIL $area/$name: does not build"; grep -m6 -E 'error|undefined' "$work/build.log" | cut -c1-220; return 1; }
  # shellcheck disable=SC2086
  (cd "$(dirname "$c")" && timeout -k 5 "$limit" node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/host" $(say env | sed 's/^/--env /') $host "$work/program.wasm" $args < /dev/null; echo "exit $?") > "$work/host.out" 2> "$work/host.err"
  if cmp -s "$work/host.out" "$exp"; then echo "PASS $area/$name"; return 0; fi
  echo "FAIL $area/$name: < Linux, > host"; diff "$exp" "$work/host.out" | head -14 | cut -c1-200; grep -v '^ *at ' "$work/host.err" | head -4 | cut -c1-240; return 1
}
# What a library of lib: is linked with, as flags of either compiler.
beside () { case $1 in *:*) echo '-Wl,-rpath,$ORIGIN' $(for other in $(echo "${1#*:}" | tr , ' '); do echo -l:$other.so; done) ;; esac; }
# Where a build of a kind finds the headers a developer asks for by flag.
compat () { case $1 in forkpic) echo "$ROOT/build/sysroots/sysroot-forkpic/include/compat" ;; fork) echo "$ROOT/build/sysroots/sysroot/include/compat" ;; pic) echo "$ROOT/build/sysroots/sysroot-exnref-ehpic/include/compat" ;; *) echo "$ROOT/build/sysroots/sysroot-exnref-eh/include/compat" ;; esac; }
# Whether this computer runs a kernel as Linux's distributions build it, whose answers are the ones to record and to hold a test to. A kernel
# with no loadable modules (no /proc/modules) is a cut-down build for a virtual machine: it has no kexec and no modules, so calls that an
# ordinary user is refused with EPERM answer ENOSYS there, and more like it.
own_kernel () { [ -e /proc/modules ]; }
export -f one beside compat own_kernel
# The Linux half runs with its own process numbers, process group and System V objects, as an ordinary user: what it signals or
# leaves behind stays there. (kill(0, ...) would else reach whatever shares the runner's process group.)
if [ "$(id -u)" = 0 ]; then
  id orv > /dev/null 2>&1 || { echo "as root, the Linux half needs an ordinary user named orv" >&2; exit 1; }
  if unshare -pif --ipc --mount-proc true 2> /dev/null; then SANDBOX="setsid -w unshare -pif --ipc --mount-proc runuser -u orv --"; else SANDBOX="setsid -w runuser -u orv --"; fi
elif unshare -Upif --map-current-user --ipc --mount-proc true 2> /dev/null; then SANDBOX="setsid -w unshare -Upif --map-current-user --ipc --mount-proc"
else echo "this computer allows no process namespace (unshare), so the Linux half is not run here: use a machine of its own" >&2; exit 1; fi
# What a test may say it needs of the Linux half: `ids`, other users' numbers, which a sandbox without root does not have; `nice`, to be started at
# the ordinary priority; `ioprio`, at the ordinary disk priority (none set); `init`, a process 1 of the sandbox that is another user's.
LACKS=; case $SANDBOX in *map-current-user*) LACKS="$LACKS ids" ;; esac; [ "$(nice)" = 0 ] || LACKS="$LACKS nice"
case "$($SANDBOX ionice 2> /dev/null)" in none:*) ;; *) LACKS="$LACKS ioprio" ;; esac
! $SANDBOX sh -c 'kill -0 1' 2> /dev/null || LACKS="$LACKS init"
export SANDBOX LACKS
if [ $RECORD = yes ] && ! own_kernel; then echo "--record refuses: this computer's kernel is not Linux's own, so what it prints is not recorded" >&2; exit 1; fi
[ $RUN = bare ] && exec $SANDBOX "$@"
if [ $RUN = clean ]; then
  mkdir -p "$FOLDER/home" "$FOLDER/tmp"; cd "$FOLDER" || exit 1; user=$(id -un); [ "$user" != root ] || { user=orv; chown orv "$FOLDER" "$FOLDER/home" "$FOLDER/tmp"; }
  # shellcheck disable=SC2086
  exec $SANDBOX env -i HOME="$FOLDER/home" TMPDIR="$FOLDER/tmp" PATH=/usr/local/bin:/usr/bin:/bin USER="$user" LOGNAME="$user" SHELL=/bin/sh LANG=C ${TEST_ENV:-} "$@" < "${TEST_STDIN:-/dev/null}"
fi

# The programs of a list, one a line: id, sources, shared library sources, flags, separated by ";".
suite_programs () {
  local list=$1 root=$2 glob rest word file extra libs flags wflags args tag s l f w a
  declare -A at
  while read -r glob rest; do
    case $glob in ''|'#'*|url|sum|root|prepare|kind|native|wasm|compare) continue ;; '!'*) for file in $root/${glob#!}; do unset "at[${file#$root/}]"; done; continue ;; esac
    # <program>#<tag> is a run of its own of the same source, for a program run with several sets of arguments.
    tag=; case $glob in *'#'*) tag=#${glob#*#}; glob=${glob%%#*} ;; esac
    extra= libs= flags= wflags=
    args=
    for word in $rest; do case $word in a=*) args="$args ${word#a=}" ;; +*) extra="$extra ${word#+}" ;; so=*) libs="$libs ${word#so=}" ;; w=*) wflags="$wflags ${word#w=}" ;; *) flags="$flags $word" ;; esac; done
    for file in $root/$glob; do [ -f "$file" ] && { word=${file#$root/}$tag; at[$word]="${at[$word]:-${file#$root/};;;;}"; IFS=';' read -r s l f w a <<< "${at[$word]}"; at[$word]="$s$extra;$l$libs;$f$flags;$w$wflags;$a$args"; }; done
  done < "$list"
  for file in "${!at[@]}"; do tag=; case $file in *'#'*) tag=#${file#*#} ;; esac; word=${file%%#*}; echo "${word%.c}$tag;${at[$file]}"; done | sort
}
suite_one () {
  umask 022
  local id sources libs flags wflags args work lib so kind calls pie= limit=40 status native=cc wasm=wasixcc
  [ -z "$SUITE_STOP" ] || [ "$(date +%s)" -lt "$SUITE_STOP" ] || return 0
  IFS=';' read -r id sources libs flags wflags args <<< "$1"
  case " $sources " in *.cpp[\ *]*) native=c++ wasm=wasix++ ;; esac
  work=$OUT/suite-$SUITE/${id//\//-}; rm -rf "$work"; mkdir -p "$work/linux" "$work/host"
  cd "$SUITE_ROOT" || return 1
  flags="$flags -I$(dirname "$id")"
  # shellcheck disable=SC2086
  { for lib in $libs; do so=$(basename "$lib" .c).so; cc -O1 -w -shared -fPIC $flags "$lib" -o "$work/$so" && cp "$work/$so" "$work/linux/$so" || false; done &&
    $native -O1 -w $sources -o "$work/linux-program" $flags $SUITE_NATIVE -lpthread -lrt -lutil -ldl -lresolv -lm -lcrypt; } > "$work/linux-build.log" 2>&1 || { echo "LINUX $id does not build"; return 0; }
  [ "$(id -u)" != 0 ] || chown -R orv "$work"
  # shellcheck disable=SC2086
  (cd "$work/linux" && HOME=$work/linux TMPDIR=$work/linux $SANDBOX bash -c 'ulimit -v 4000000; timeout -k 5 "$1" ../linux-program "${@:2}"; echo "exit $?"' test "$limit" $args < /dev/null) > "$work/linux.out" 2> "$work/linux.err"
  status=$(tail -1 "$work/linux.out"); [ "$status" = "exit 0" ] || { echo "LINUX $id $status"; return 0; }
  [ $LINUX = yes ] && { echo "PASS $id"; return 0; }
  # shellcheck disable=SC2086
  calls=$(cat $sources $libs)
  if [ "$SUITE_KIND" = eh ]; then kind=eh; set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no
  elif [ "$SUITE_KIND" = fork ]; then kind=fork; set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes
  elif [ "$SUITE_KIND" = pic ] || [ -n "$libs" ] || grep -qw dlopen <<< "$calls"; then kind=pic; set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes; [ -z "$libs" ] || pie=-Wl,-pie
  elif grep -qwE 'fork|vfork|daemon|forkpty|popen|system' <<< "$calls"; then kind=fork; set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes
  else kind=eh; set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no; fi
 
  wflags=${wflags//\%/$(compat $kind)}
  # shellcheck disable=SC2086
  { for lib in $libs; do env "$@" WASIXCC_SYSROOT_PREFIX="$ROOT/build/sysroots" wasixcc -O1 -w -shared $flags "$lib" -o "$work/host/$(basename "$lib" .c).so" || false; done &&
    env "$@" WASIXCC_SYSROOT_PREFIX="$ROOT/build/sysroots" $wasm -O1 -w $sources -o "$work/program.wasm" $flags $wflags $SUITE_WASM $pie; } > "$work/build.log" 2>&1 ||
    { echo "FAIL $id build ($kind): $(grep -m1 -E 'undefined symbol|error:' "$work/build.log" | sed 's/.*\(undefined symbol\|error:\)/\1/' | cut -c1-120)"; return 0; }
  mkdir -p "$work/host/tmp"
  (cd "$work" && timeout -k 5 "$limit" node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/host" program.wasm $args < /dev/null; echo "exit $?") > "$work/host.out" 2> "$work/host.err"
  status=$(tail -1 "$work/host.out")
  if [ "$status" = "exit 0" ] && { [ -z "$SUITE_COMPARE" ] || cmp -s "$work/linux.out" "$work/host.out"; }; then echo "PASS $id"; rm -f "$work/program.wasm"; return 0; fi
  echo "FAIL $id run $status: $(cat "$work/host.out" "$work/host.err" | grep -v -E '^ *at |^exit ' | grep -m1 . | cut -c1-140)"
}
# Binaries are most of what a suite leaves on the disk.
suite_clean () {
  suite_one "$1"
  [ -n "${KEEP:-}" ] || rm -rf "$OUT/suite-$SUITE/$(cut -d';' -f1 <<< "$1" | tr / -)"/{linux-program,program.wasm,*.so,linux/*.so,host/*.so}
}
export -f suite_one suite_clean
if [ -n "$SUITE" ]; then
  list=$ROOT/libc/suites/$SUITE.list; [ -f "$list" ] || { echo "no list $list"; exit 1; }
  # A suite signals whatever it can see, so it runs only where the sandbox has process numbers of its own.
  case $SANDBOX in *unshare*) ;; *) echo "a suite needs a process namespace (unshare), and this computer allows none" >&2; exit 1 ;; esac
  from=$ROOT/build/suites/$SUITE
  if [ ! -f "$from/.fetched" ]; then
    rm -rf "$from"; mkdir -p "$from"
    sum=$(awk '$1=="sum"{print $2}' "$list")
    curl -fsSL -o "$from/.archive" "$(awk '$1=="url"{print $2}' "$list")" && { [ -z "$sum" ] || echo "$sum  $from/.archive" | sha256sum -c --status; } &&
      tar xzf "$from/.archive" --strip-components=1 -C "$from" && rm "$from/.archive" && touch "$from/.fetched" || { echo "cannot fetch $SUITE, or it does not have its checksum"; exit 1; }
  fi
  export SUITE SUITE_ROOT=$from/$(awk '$1=="root"{print $2}' "$list")
  built=$ROOT/build/suites/$SUITE-built prepare=$(awk '$1=="prepare"{print $2}' "$list")
  [ -z "$prepare" ] || bash "$ROOT/$prepare" "$from" "$built" || exit 1
  line () { sed -n "s|^$1 ||p" "$list" | sed "s|@|$built|g"; }
  export SUITE_KIND=$(line kind) SUITE_NATIVE=$(line native) SUITE_WASM=$(line wasm) SUITE_COMPARE=$(line compare)
  chmod a+rx "$ROOT/build" 2> /dev/null; mkdir -p "$OUT/suite-$SUITE"
  programs=$(suite_programs "$list" "$SUITE_ROOT")
  # By the program's name alone: a flag may name a folder, such as syscalls/utils, that another program's name starts like.
  [ $# = 0 ] || programs=$(awk -F';' 'NR == FNR { want[$0] = 1; next } { for (part in want) if (index($1, part)) { print; break } }' <(printf '%s\n' "$@") - <<< "$programs")
  log=${SUITE_LOG:-$OUT/suite-$SUITE.log}
  [ -n "${SUITE_LOG:-}" ] || : > "$log"
  touch "$log"
  todo=$(awk -F';' 'FILENAME != "-" { split($0, word, " "); done[word[2]] = 1; next } !($1 in done)' "$log" - <<< "$programs")
  export SUITE_STOP=${SUITE_SECONDS:+$(($(date +%s) + SUITE_SECONDS))}
  [ -z "$todo" ] || tr '\n' '\0' <<< "$todo" | xargs -0 -P "${JOBS:-4}" -I{} bash -c 'suite_clean "$1"' suite {} >> "$log"
  left=$(awk -F';' 'FILENAME != "-" { split($0, word, " "); done[word[2]] = 1; next } !($1 in done)' "$log" - <<< "$programs" | grep -c .)
  [ "$left" = 0 ] || echo "MORE $left programs are not run yet: run this again"
  pass=$(grep -c '^PASS' "$log"); fail=$(grep -c '^FAIL' "$log")
  echo "RESULT $SUITE: $pass of $((pass + fail)) that pass on this computer's Linux pass here ($(grep -c '^LINUX' "$log") do not pass on Linux); $log"
  exit 0
fi
[ $# = 0 ] && set -- $(cd "$ROOT/libc/orivon" && ls -d */tests programs/*/tests | sed 's,/tests$,,')
list=$(for want in "$@"; do [ -d "$ROOT/libc/orivon/$want/tests" ] && { ls "$ROOT/libc/orivon/$want/tests/"*.c "$ROOT/libc/orivon/$want/tests/"*.cpp 2>/dev/null; continue; }; case $want in */*) f=$ROOT/libc/orivon/${want%/*}/tests/${want##*/}; [ -e "$f.cpp" ] && echo "$f.cpp" || echo "$f.c" ;; *) ls "$ROOT/libc/orivon/$want/tests/"*.c 2>/dev/null ;; esac; done)
[ -n "$list" ] || { echo "no test of: $*"; exit 1; }
echo "$list" | xargs -P "${JOBS:-4}" -I{} bash -c 'one {}' | tee "$OUT.log" 2>/dev/null
pass=$(grep -c '^PASS' "$OUT.log"); fail=$(grep -c '^FAIL' "$OUT.log"); echo "RESULT $([ "$fail" = 0 ] && [ "$pass" -gt 0 ] && echo PASS || echo FAIL): $pass passed, $fail failed"
[ "$fail" = 0 ] && [ "$pass" -gt 0 ]
