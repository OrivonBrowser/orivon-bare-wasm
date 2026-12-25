# bison's own test suite, the groups that pass on this computer's Linux without a C compiler or Perl (the host has neither):
# what bison reports, warns about and writes. After bison.sh, bash.sh, coreutils.sh, sed.sh, grep.sh, diffutils.sh,
# gawk.sh and ../term-tools/m4.sh.
#   bison-tests.sh [group number...]     all of them without one
. "$(dirname "$0")/common.sh"
set +e
: "${SHIM:?SHIM names a checkout of orivon-shim}"
src=$OUT/src/bison-3.8.2
work=$OUT/bison-tests
rm -rf "$work"; mkdir -p "$work"
# Both sides lie at one path: what the suite writes names it.
root=$work/root
prepare () { # prepare <kind>: the source's tests and data beside that build's bison, at $root/r
  local b=$OUT/bison-$1
  rm -rf "$root"; mkdir -p "$root/r/src" "$root/r/build/src" "$root/bin" "$root/usr/bin" "$root/tmp" "$root/etc"
  cp -r "$src/tests" "$src/data" "$src/build-aux" "$root/r/src/" 2> /dev/null
  cp -r "$b/tests" "$b/lib" "$root/r/build/"; cp "$b/src/bison" "$root/r/build/src/"
  sed -i "s,$src,$root/r/src,g; s,$b,$root/r/build,g" "$root/r/build/tests/atconfig" "$root/r/build/tests/atlocal" "$root/r/build/tests/bison"
  sed -i "s/^: \${CC=.*/CC=false/; s/^: \${CXX=.*/CXX=false/; s/^: \${PERL=.*/PERL=/" "$root/r/build/tests/atlocal"
}
prepare linux
[ $# -gt 0 ] || set -- 1-776
[ "$(id -u)" != 0 ] || chown -R orv "$work"
timeout -k 5 1500 bash "$ROOT/libc/test.sh" --run "$root" bash -c "cd r/build/tests && bash ../../src/tests/testsuite -C . $*" < /dev/null > "$work/linux.log" 2>&1
passed () { sed -n 's/^ *\([0-9][0-9]*\): .* ok\( .*\)\?$/\1/p' "$1"; }
list=$(passed "$work/linux.log" | tr '\n' ' ')
[ -n "$list" ] || { echo "bison: nothing passed on Linux ($work/linux.log)"; exit 1; }
prepare wasm
cp "$OUT"/bin-wasm/* "$root/bin/"; cp "$OUT/bash-wasm/bash" "$root/bin/bash"; cp "$OUT/bash-wasm/bash" "$root/bin/sh"
cp "$OUT/m4-wasm/src/m4" "$root/usr/bin/"
# The files are the guest's "/", so the path they have on this computer is under it too.
mkdir -p "$root$root"; cp -al "$root/r" "$root$root/"
timeout -k 5 3000 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$root" --env PATH=/bin --env HOME=/tmp --env TMPDIR=/tmp \
  "$root/bin/bash" -c "cd $root/r/build/tests && bash ../../src/tests/testsuite -C . $list" < /dev/null > "$work/host.log" 2>&1
passed "$work/host.log" > "$work/host.passed"
n=0 same=0
for t in $list; do n=$((n + 1)); if grep -q -x "$t" "$work/host.passed"; then same=$((same + 1)); else echo "FAIL $t $(sed -n "s/^ *$t: *//p" "$work/host.log" | head -1)"; fi; done
echo "RESULT bison tests: $same of $n that pass on Linux without a compiler pass on the host"
