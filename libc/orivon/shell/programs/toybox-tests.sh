#!/bin/bash
# toybox-tests.sh [test...]: toybox's own tests (tests/*.test) for the utilities in toybox.list, on this computer's Linux in
# the sandbox of libc/test.sh against a toybox built here, and on the host against the utilities a site gets when it ships
# none. After build.sh (which lays the utilities in $SHIM) and programs/term/bash.sh, whose bash runs the test files.
#   TOYBOX_SRC  a tree of the toybox release the tests are read from (build/programs/toybox, as build.sh leaves it)
# Prints a line for each assertion that passes on Linux and not here, and the count. chmod's are left out: they wait for
# the modes of another user.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../../.." && pwd)
: "${SHIM:?SHIM names a checkout of the host}"
OUT=${PROG_OUT:-$ROOT/build/programs}
SRC=${TOYBOX_SRC:-$OUT/toybox}
work=$OUT/toybox-tests
rm -rf "$work"; mkdir -p "$work/results" "$work/linux" "$work/host/bin" "$work/host/bash" "$work/host/tmp" "$work/host/t" "$work/host/root"
# The native toybox of the same configuration.
cp -a "$SRC" "$work/native"
(cd "$work/native" && make clean > /dev/null 2>&1; for name in $(cat "$HERE/toybox.list"); do echo "CONFIG_$(echo "$name" | tr a-z A-Z)=y"; done > mini.config
  printf 'CONFIG_TOYBOX=y\nCONFIG_TOYBOX_FLOAT=y\nCONFIG_TOYBOX_HELP=y\n' >> mini.config
  make allnoconfig KCONFIG_ALLCONFIG=mini.config && make toybox) > "$work/native.log" 2>&1 || { echo "linux toybox: not built ($work/native.log)"; exit 1; }
mkdir -p "$work/linux/bin"
for name in $(cat "$HERE/toybox.list"); do ln -s "$work/native/toybox" "$work/linux/bin/$name"; done
cp -a "$SRC/tests" "$work/linux/tests"; cp "$SRC/scripts/runtest.sh" "$work/linux/"
cp -a "$SRC/tests" "$work/host/t/tests"; cp "$SRC/scripts/runtest.sh" "$work/host/t/"
cp "$OUT/bash-wasm/bash" "$work/host/bash/bash"
# The groups and the user the tests name, which every Linux has.
mkdir -p "$work/host/etc"; printf 'root:x:0:\nsys:x:3:\nuser:x:1000:\nnogroup:x:65534:\n' > "$work/host/etc/group"
# run.sh <tests folder> <file> <command>: one test file, every assertion, as scripts/test.sh runs it.
cat > "$work/one.sh" <<'EOT'
here=$1 name=$2
# toyonly asks whether the command is toybox, which a utility the host answers does not show by its path.
export FILES=$here/tests/files TEST_HOST=1 IS_TOYBOX=toybox VERBOSE=all LC_COLLATE=C SED=sed
w=$(mktemp -d); cd "$w"; export TESTDIR=$w; mkdir testdir; cd testdir
. "$here/runtest.sh"
CMDNAME=$name C=$(command -v $name)
(. "$here/tests/$name.test")
EOT
cp "$work/one.sh" "$work/linux/one.sh"; cp "$work/one.sh" "$work/host/t/one.sh"
[ "$(id -u)" != 0 ] || chown -R orv "$work"
export ROOT work SHIM
one () {
  local name=$1
  TEST_ENV="PATH=$work/linux/bin:/usr/bin:/bin" timeout -k 5 120 bash "$ROOT/libc/test.sh" --run "$work/linux" \
    bash "$work/linux/one.sh" "$work/linux" $name < /dev/null > "$work/results/$name.linux" 2>&1
  timeout -k 5 900 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/host" --env PATH=/bin --env HOME=/root --env TMPDIR=/tmp \
    --env USER=user --path /bash/bash --argv0 bash "$work/host/bash/bash" /t/one.sh /t $name < /dev/null > "$work/results/$name.host" 2>&1
  return 0
}
export -f one
[ $# -gt 0 ] || set -- $(for name in $(cat "$HERE/toybox.list"); do [ -f "$SRC/tests/$name.test" ] && [ $name != chmod ] && echo $name; done)
printf '%s\n' "$@" | xargs -P "${JOBS:-2}" -I{} bash -c 'one {}'
# An assertion passes on the host when it printed PASS for the same name as often as on Linux.
all=0 same=0
for name; do
  while IFS=$'\t' read -r count line; do
    all=$((all + count)); got=$(grep -a -c -x -F "PASS: $line" "$work/results/$name.host"); [ "$got" -lt "$count" ] || got=$count
    same=$((same + got)); [ "$got" = "$count" ] || echo "FAIL $name: $line"
  done < <(sed -n 's/^PASS: //p' "$work/results/$name.linux" | sort | uniq -c | sed $'s/^ *\\([0-9]*\\) /\\1\t/')
done
echo "RESULT toybox tests: $same of $all assertions that pass with toybox on Linux pass on the host"
