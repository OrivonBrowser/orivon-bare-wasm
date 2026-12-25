# bash 5.3's own tests (tests/run-*), on this computer's Linux in the sandbox of test.sh and on the host, after bash.sh, coreutils.sh,
# diffutils.sh, grep.sh, sed.sh, gawk.sh and findutils.sh. Each run-* prints nothing when bash behaves as its test expects.
#   bash-tests.sh [name...]      all of them without a name
# Prints "SAME name" or "DIFF name" (what Linux printed and what the host did are in $OUT/bash-tests/{linux,host}/name) and a count.
. "$(dirname "$0")/common.sh"
set +e # a test that differs ends with a status of its own
: "${SHIM:?SHIM names a checkout of orivon-shim}"
src=$OUT/src/bash-5.3
work=$OUT/bash-tests
rm -rf "$work"; mkdir -p "$work/linux" "$work/host" "$work/sb" "$work/root/bin" "$work/root/tmp" "$work/root/etc" "$work/root/root" "$work/root/build" "$work/sb/build"
cp -a "$src/tests" "$work/sb/tests"; cp -a "$src/tests" "$work/root/tests"
for p in recho zecho printenv xcase; do cp "$OUT/bash-linux/$p" "$work/sb/tests/$p"; cp "$OUT/bash-wasm/$p" "$work/root/tests/$p"; done
cp "$OUT/bash-linux/bash" "$work/sb/bash"
cp "$OUT/bash-wasm/bash" "$work/root/bin/bash"
# Every program the other recipes built, as a site ships them in /bin.
cp "$OUT"/bin-wasm/* "$work/root/bin/"
cp "$OUT/bash-wasm/bash" "$work/root/bin/bash"
[ -e "$work/root/bin/sh" ] || cp "$OUT/bash-wasm/bash" "$work/root/bin/sh"
# The files that are executable as unpacked: a test relies on the others not being.
runnable=$(cd "$src/tests" && find . -maxdepth 1 -type f -perm -u+x -printf '%P ')
[ $# -gt 0 ] || set -- $(ls "$src/tests" | grep '^run-' | grep -v -E '^run-(all|minimal|gprof)$|~$|\.orig$' | sed 's/^run-//')
same=0 n=0 right=0 both=0
for t; do
  n=$((n + 1))
  TEST_ENV="THIS_SH=$work/sb/bash BUILD_DIR=$work/sb/build BASH_TSTOUT=$work/sb/tmp/tstout PATH=$work/sb/tests:/usr/bin:/bin" \
    timeout -k 5 120 bash "$ROOT/libc/test.sh" --run "$work/sb" sh -c "cd tests && sh run-$t" < /dev/null > "$work/linux/$t" 2>&1
  # A file a site ships has no mode until the program gives it one, unlike one unpacked on this computer.
  timeout -k 5 240 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/root" --env THIS_SH=/bin/bash --env BUILD_DIR=/build \
    --env BASH_TSTOUT=/tmp/tstout --env TMPDIR=/tmp --env HOME=/root --env PATH=/tests:/bin --env USER="$(id -un)" --cwd /tests \
    "$work/root/bin/bash" -c "chmod +x $runnable; exec /bin/bash run-$t" < /dev/null > "$work/host/$t" 2>&1
  st=$?
  # The two differ in where the tests lie, which some messages name.
  # A run-* prints only warnings when bash did what its .right file says.
  quiet=1; grep -q -v '^warning: ' "$work/host/$t" && quiet=0
  right=$((right + quiet))
  if cmp -s <(sed "s,$work/sb,,g" "$work/linux/$t") "$work/host/$t"; then same=$((same + 1)); echo "SAME $t"; else
    echo "DIFF $t (host status $st, $(wc -l < "$work/host/$t") lines$([ $quiet = 1 ] && echo ', as .right says'))"; [ $quiet = 1 ] && both=$((both + 1)); fi
done
echo "RESULT bash tests: $same of $n print on the host what they print on Linux; $right of $n print on the host nothing their .right file does not; $((same + both)) of $n one or the other"
