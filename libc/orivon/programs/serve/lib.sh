# What every recipe here shares. A recipe names a pinned release and says how it is built and tested; it patches nothing.
#
#   bash libc/orivon/programs/serve/<name>.sh [fetch] [linux] [host] [test-linux] [test-host]
#
# fetch downloads and checks the archive. Every other step runs the program's own build scripts and code, so it runs in the
# sandbox of libc/test.sh. PROGRAMS_CACHE holds sources and builds (build/programs); nothing there is committed.
set -u
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd); ROOT=$(cd "$HERE/../../../.." && pwd)
CACHE=${PROGRAMS_CACHE:-$ROOT/build/programs}; JOBS=${JOBS:-2}
: "${SHIM:?SHIM names a checkout of orivon-shim}"
# A library built here for the host, such as OpenSSL, is installed for the programs after it to find.
WASM_DEPS=$CACHE/deps

fetch () {
  mkdir -p "$CACHE/dl"
  [ -f "$CACHE/dl/$NAME.tgz" ] || curl -fsSL --limit-rate 3M -o "$CACHE/dl/$NAME.tgz" "$URL" || return 1
  echo "$SUM  $CACHE/dl/$NAME.tgz" | sha256sum -c --status || { echo "$NAME: the archive is not the pinned one"; return 1; }
}
# unpack <side> [tar exclude...]: a fresh source tree for one side, $CACHE/<name>/<side>.
unpack () {
  local dir=$CACHE/$NAME/$1; shift
  [ -f "$dir/.unpacked" ] && return 0
  mkdir -p "$dir" && tar xf "$CACHE/dl/$NAME.tgz" --strip-components=1 -C "$dir" "$@" && touch "$dir/.unpacked"
}
# The compiler for a build: KIND eh (no fork), fork (asyncify, with fork and vfork), pic or forkpic (fork and pic).
wasm_env () {
  export CC=wasixcc CXX=wasix++ AR=llvm-ar RANLIB=llvm-ranlib NM=llvm-nm STRIP=true CONFIG_SITE=$HERE/config.site
  export PATH="$BW_TOOLS/llvm/bin:$PATH" PKG_CONFIG_LIBDIR=$WASM_DEPS/lib/pkgconfig
  case ${KIND:-eh} in
    fork) export WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes ;;
    pic) export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes WASIXCC_RUN_WASM_OPT=no ;;
    forkpic) export WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=yes ;;
    *) export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=no ;;
  esac
}
# The same from the kit a developer downloads (libc/kit), which orivon-configure then needs nothing added to. KIT names one
# that is unpacked and set up.
kit_env () {
  : "${KIT:?KIT names an unpacked kit: libc/kit/make.sh, then bin/orivon-setup in it}"
  export PATH="$KIT/bin:$PATH" ORIVON_BUILD=${KIND:-eh} ORIVON_PREFIX=$WASM_DEPS
}
# wasm <seconds> <folder> <program.wasm> [args]: runs a program on the host with <folder> as its "/".
wasm () {
  local limit=$1 root=$2; shift 2
  timeout -k 5 "$limit" node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$root" "$@"
}
# A test program that runs one test by name is judged test by test: what passes on Linux is then tried here.
# per_test <results> <command...>: runs "<command> <name>" for each name on stdin, and writes "PASS name" or "FAIL name status".
per_test () {
  local out=$1; shift
  : > "$out"; mkdir -p "$out.d"
  xargs -P "$JOBS" -I{} bash -c 'name=$1; shift; "$@" "$name" > "$0/$(printf %s "$name" | tr -c "A-Za-z0-9_." _)" 2>&1 < /dev/null; s=$?; [ $s = 0 ] && echo "PASS $name" || echo "FAIL $name $s"' "$out.d" {} "$@" >> "$out"
}
export -f wasm
# The two builds of a program that configures itself in its own tree. make goes on past a part that does not build.
auto_linux () { unpack linux && cd "$CACHE/$NAME/linux" && ./configure "$@" && make -j "$JOBS"; }
auto_host () { unpack host && wasm_env && cd "$CACHE/$NAME/host" && configure_step ./configure --host=wasm32-unknown-linux-musl "$@" && make -k -j "$JOBS"; }
# configure links programs it never runs, some declaring a function with other types than the library's. wasixcc names the
# libraries before the objects, which makes such a link an invalid module that wasm-opt refuses, and every function would
# read as missing. So configure links without it.
configure_step () { WASIXCC_RUN_WASM_OPT=no "$@"; }
recipe () {
  [ $# = 0 ] && set -- fetch linux host test-linux test-host
  local step status=0
  for step in "$@"; do
    case $step in
      fetch) fetch || return 1 ;;
      *) mkdir -p "$CACHE/$NAME/log" "$WASM_DEPS"
         # As root the sandbox is the user orv (libc/test.sh), who writes here.
         [ "$(id -u)" != 0 ] || chown orv "$CACHE" "$CACHE/$NAME" "$WASM_DEPS"
         if [ -n "${IN_SANDBOX:-}" ]; then "${step/-/_}"; else
           # What has to be done as this computer's own user, outside the sandbox: a mount.
           ! declare -F "before_${step/-/_}" > /dev/null || "before_${step/-/_}"
           # The sandbox runs as an ordinary user when this one is root.
           [ "$(id -u)" != 0 ] || chown orv "$CACHE" "$CACHE/$NAME" "$CACHE/$NAME/log"
           IN_SANDBOX=yes HOME=$CACHE/$NAME TMPDIR=$CACHE/$NAME/log bash "$ROOT/libc/test.sh" --sandbox bash "$0" "$step" > "$CACHE/$NAME/log/$step.log" 2>&1
           status=$?; echo "$NAME $step: $([ $status = 0 ] && echo ok || echo "FAILED $status")"
           [ $status = 0 ] || { case $step in test*) ;; *) return 1 ;; esac; }
         fi ;;
    esac
  done
}
