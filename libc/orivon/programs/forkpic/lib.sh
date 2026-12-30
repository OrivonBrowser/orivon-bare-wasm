# What the recipes of this folder share: programs that both fork and load libraries, built as forkpic. Each recipe is run as
# those of ../serve (its lib.sh says how), with PROGRAMS_CACHE for sources and builds.
. "$(dirname "${BASH_SOURCE[0]}")/../serve/lib.sh"
KIND=forkpic
# A certificate file this user may not read would put a warning of node among the lines compared.
unset NODE_EXTRA_CA_CERTS
# get <name> <url> <sha256>: an archive beside the recipe's own.
get () {
  mkdir -p "$CACHE/dl"
  [ -f "$CACHE/dl/$1.tgz" ] || curl -fsSL --limit-rate 3M -o "$CACHE/dl/$1.tgz" "$2" || return 1
  echo "$3  $CACHE/dl/$1.tgz" | sha256sum -c --status || { echo "$1: the archive is not the pinned one"; return 1; }
}
# tree <archive> <folder>: a fresh copy of an archive's source.
tree () { rm -rf "$2"; mkdir -p "$2" && tar xf "$CACHE/dl/$1.tgz" --strip-components=1 -C "$2"; }
# shell <root>: the shell a site is given, where a program looks for it.
shell () { mkdir -p "$1/bin" "$1/tmp" && zcat "$SHIM/src/shim/wasix/programs/dash.wasm.gz" > "$1/bin/sh" && chmod +x "$1/bin/sh"; }
# same <name> <linux output> <host output>
same () { if cmp -s "$2" "$3"; then echo "PASS $1"; else echo "FAIL $1: < Linux, > host"; diff "$2" "$3" | head -30; return 1; fi; }
# wasm as in ../serve, but the run is stopped past HOSTRUN_MB (2048) of memory, so that one that runs away takes nothing
# else of this computer with it.
wasm () {
  local limit=$1 root=$2; shift 2
  timeout -k 5 "$limit" node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$root" "$@" <&0 &
  local run=$! node
  ( while kill -0 $run 2> /dev/null; do
      for node in $(pgrep -P $run); do
        [ "$(($(ps -o rss= -p "$node" 2> /dev/null || echo 0) / 1024))" -le "${HOSTRUN_MB:-2048}" ] || { echo "stopped past ${HOSTRUN_MB:-2048} MB" >&2; kill -9 "$node"; }
      done
      sleep 1
    done ) > /dev/null 2>&1 &
  local watch=$!
  wait $run; local status=$?
  kill $watch 2> /dev/null
  return $status
}
