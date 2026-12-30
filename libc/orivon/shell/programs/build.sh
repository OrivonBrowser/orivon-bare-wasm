#!/bin/bash
# build.sh [folder]: builds the files a site gets when a program of it asks for a shell, a utility or a font it does not
# ship: dash (sh), toybox (the utilities) and DejaVu Sans, from the pinned sources below, with this library. They are laid
# compressed in the folder named (the host's src/shim/wasix/programs, of $SHIM, without one), with commands.json saying
# what each program answers to, and their licences.
# Needs scripts/env.sh sourced and `bash libc/dev.sh fork`: a shell forks, so both programs are the asyncify build.
#   WORK  where sources are fetched and built (build/programs)
#   JOBS  make jobs, 2 by default
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../../.." && pwd)
OUT=${1:-${SHIM:?SHIM names a checkout of the host, or name the folder to write}/src/shim/wasix/programs}
WORK=${WORK:-$ROOT/build/programs} JOBS=${JOBS:-2}
mkdir -p "$WORK" "$OUT"; OUT=$(cd "$OUT" && pwd)

TOYBOX=toybox-0.8.12 FONT=dejavu-fonts-ttf-2.37

fetch () { # <file> <url> <sha256>
  [ -f "$WORK/$1" ] || curl -sSfL -o "$WORK/$1" "$2"
  echo "$3  $WORK/$1" | sha256sum -c --quiet - || { echo "$1: not the pinned file" >&2; exit 1; }
}
unpack () { rm -rf "${WORK:?}/$2"; mkdir -p "$WORK/$2"; tar xf "$WORK/$1" -C "$WORK/$2" --strip-components=1; }

# Ubuntu's copy of dash and GitHub's tag of toybox: their own servers are not reachable from everywhere.
fetch dash.tar.gz "http://archive.ubuntu.com/ubuntu/pool/main/d/dash/dash_0.5.13.5.orig.tar.gz" 40090101a2a491f13e901d3d48e90414f26634628b9bfff35ff540363c227a7d
fetch toybox.tar.gz "https://codeload.github.com/landley/toybox/tar.gz/refs/tags/${TOYBOX#toybox-}" 3c529d93923dde67d048e7bcbd5d1bc0dd1ad09362269e2415f5f2eaab349b5b
fetch dejavu.tar.bz2 "https://github.com/dejavu-fonts/dejavu-fonts/releases/download/version_2_37/$FONT.tar.bz2" fa9ca4d13871dd122f61258a80d01751d603b4d3ee14095d65453b4e846e17d7

export WASIXCC_SYSROOT_PREFIX=$ROOT/build/sysroots WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes

# The last pass over a program, for size; asyncify ran at the link.
smaller () { wasm-opt -Oz --strip-debug --strip-producers --enable-threads --enable-bulk-memory --enable-mutable-globals --enable-sign-ext --enable-nontrapping-float-to-int "$1" -o "$2"; }
# No name or time in the compressed file, so the same sources give the same bytes.
pack () { gzip -9 -n -c "$1" > "$OUT/$2.gz"; echo "$2: $(wc -c < "$1") bytes, $(wc -c < "$OUT/$2.gz") compressed"; }

build_dash () {
  unpack dash.tar.gz dash
  # configure's probes declare functions wrongly on purpose, which asyncify cannot read, so its programs are not rewritten.
  (cd "$WORK/dash" && WASIXCC_RUN_WASM_OPT=no ./configure --host=wasm32-unknown-linux-musl CC=wasixcc AR=llvm-ar RANLIB=llvm-ranlib CC_FOR_BUILD=cc CFLAGS=-Os &&
    make -j "$JOBS") > "$WORK/dash.log" 2>&1 || { grep -m20 -E 'error|undefined symbol' "$WORK/dash.log"; echo "dash: NOT BUILT ($WORK/dash.log)"; return 1; }
  smaller "$WORK/dash/src/dash" "$WORK/dash.wasm"
  pack "$WORK/dash.wasm" dash.wasm
}

build_toybox () {
  unpack toybox.tar.gz toybox
  # A site's programs may have no PATH at all: env and which then search the usual folders, as execvp does.
  sed -i 's|getenv("PATH")|(getenv("PATH") ?: "/usr/local/bin:/bin:/usr/bin")|' "$WORK/toybox/toys/posix/env.c" "$WORK/toybox/toys/other/which.c"
  # Exit and signal handlers declared without the signal number are called with one: Linux takes that, wasm traps.
  sed -i 's/^static void status()$/static void status(int sig)/; s/\([[:space:]]\)status();/\1status(0);/; s/else status();$/else status(0);/' "$WORK/toybox/toys/posix/dd.c"
  sed -i 's/^static void top_cursor_cleanup(void)$/static void top_cursor_cleanup(int sig)/' "$WORK/toybox/toys/posix/ps.c"
  sed -i 's/^static void tempfile_handler(void)$/static void tempfile_handler(int sig)/' "$WORK/toybox/lib/lib.c"
  # --help and --version end with 0 also for a command whose own usage errors end with 2 (grep, cmp, sort, diff), as GNU's do.
  sed -i 's/^  if (!strcmp(\*arg, "--\(help\|version\)")) {$/&\n    toys.exitval = 0;/' "$WORK/toybox/main.c"
  (
    cd "$WORK/toybox"
    for name in $(cat "$HERE/toybox.list"); do echo "CONFIG_$(echo "$name" | tr a-z A-Z)=y"; done > mini.config
    printf 'CONFIG_TOYBOX=y\nCONFIG_TOYBOX_FLOAT=y\nCONFIG_TOYBOX_HELP=y\nCONFIG_TOYBOX_HELP_DASHDASH=y\n' >> mini.config
    make allnoconfig KCONFIG_ALLCONFIG=mini.config HOSTCC=cc
    # wasm-ld has no --as-needed, which toybox asks of a Linux linker.
    CC=wasixcc HOSTCC=cc STRIP=true CPUS="$JOBS" CFLAGS=-Os LDOPTIMIZE=-Wl,--gc-sections NOSTRIP=1 make toybox
  ) > "$WORK/toybox.log" 2>&1 || { grep -m30 -E 'error|undefined symbol' "$WORK/toybox.log"; tail -5 "$WORK/toybox.log"; echo "toybox: NOT BUILT ($WORK/toybox.log)"; return 1; }
  smaller "$WORK/toybox/toybox" "$WORK/toybox.wasm"
  pack "$WORK/toybox.wasm" toybox.wasm
}

build_font () {
  unpack dejavu.tar.bz2 dejavu
  pack "$WORK/dejavu/ttf/DejaVuSans.ttf" DejaVuSans.ttf
  cp "$WORK/dejavu/LICENSE" "$OUT/LICENSE.dejavu.txt"
}

build_names () {
  local names='' name
  for name in $(cat "$HERE/toybox.list") toybox; do
    case $name in test) names="$names,\"[\"" ;; esac
    names="$names,\"$name\""
  done
  printf '{\n  "dash.wasm": ["sh", "dash"],\n  "toybox.wasm": [%s]\n}\n' "${names#,}" > "$OUT/commands.json"
}

status=0
build_dash && cp "$WORK/dash/COPYING" "$OUT/LICENSE.dash.txt" || status=1
build_toybox && cp "$WORK/toybox/LICENSE" "$OUT/LICENSE.toybox.txt" || status=1
build_font || status=1
build_names
exit $status
