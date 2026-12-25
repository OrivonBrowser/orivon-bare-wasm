# What the recipes here share beyond serve/lib.sh: servers started in the background, waited for and ended.
. "$(dirname "${BASH_SOURCE[0]}")/../serve/lib.sh"
NET=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
# linked <dir>: <dir> is the program's "/" on the host; a link inside makes a path of this computer name the same file there.
linked () { mkdir -p "$1$(dirname "$1")" && ln -sfn "$(realpath -m --relative-to="$(dirname "$1$1")" "$1")" "$1$1"; }
# mirrored [folder]: a root for the host's runs in which every path under the folder (the program's cache without one) is this
# computer's own, for a suite that writes its paths into files and compares what programs print, or starts the program from
# a folder of its own. It takes a bind mount, so as root; MIRROR names the root.
MIRROR=
mirrored () {
  MIRROR=$CACHE/$NAME/mirror; local dir=${1:-$CACHE/$NAME}
  [ "$(id -u)" = 0 ] || return 0
  mkdir -p "$MIRROR$dir" "$MIRROR/tmp" && { mountpoint -q "$MIRROR$dir" || mount --bind "$dir" "$MIRROR$dir"; } && chown orv "$MIRROR" "$MIRROR/tmp" && chmod 755 "$MIRROR"
}
# wrapped <dir> <program>...: in the host's build, a script in each program's place runs it on the host.
wrapped () { [ "${SIDE:-}" != host ] || { local dir=$1; shift; linked "$dir" && (cd "$dir" && bash "$HERE/as-linux.sh" "$dir" "$@"); }; }
# listening <tcp|udp> <port>: waits until something holds the port, 60 seconds at most.
listening () {
  local i hex; hex=$(printf %04X "$2")
  for i in $(seq 120); do
    cat /proc/net/"$1" /proc/net/"$1"6 2> /dev/null | awk -v port=":$hex" -v kind="$1" 'index($2, port) && (kind == "udp" || $4 == "0A") { found = 1 } END { exit !found }' && return 0; sleep 0.5
  done
  echo "nothing listens on $1 $2"; return 1
}
# check <name> <command...>: one line for each thing a program is used for.
PASSED=0 FAILED=0
check () {
  local name=$1; shift
  if "$@" > check.log 2>&1; then PASSED=$((PASSED + 1)); echo "PASS $name"; else FAILED=$((FAILED + 1)); echo "FAIL $name"; head -5 check.log | cut -c1-200; fi
}
checked () { echo "RESULT $PASSED of $((PASSED + FAILED))"; [ "$FAILED" = 0 ] && [ "$PASSED" -gt 0 ]; }
