#!/bin/bash
# make-tests.sh [category...]: make's own test suite. Its driver is Perl and runs on this computer; the make it drives is this
# computer's build, then the build for the host behind the wrapper of ../serve/as-linux.sh, so every recipe line runs on the
# host too, with dash as /bin/sh and the tools built here. After term/make.sh, term-bash/dash.sh, term/bash.sh, coreutils.sh, sed.sh,
# grep.sh and gawk.sh. Many of its tests also call /usr/bin/perl, which the host has none of: those fail.
# Needs root: the tests' folder is mounted inside the program's "/" so that a path means the same on both sides.
. "$(dirname "$0")/../term/common.sh"
set +e
: "${SHIM:?SHIM names a checkout of orivon-shim}"
src=$OUT/src/make-4.4.1
work=$OUT/make-tests
mountpoint -q "$work/root$work/t" 2> /dev/null && umount "$work/root$work/t"
rm -rf "$work"; mkdir -p "$work/t" "$work/root$work/t" "$work/root/bin" "$work/root/tmp" "$work/root/etc"
cp -r "$src/tests/." "$work/t/"; cp "$OUT/make-linux/tests/config-flags.pm" "$work/t/"
suite () { # suite <make> <log>
  rm -rf "$work/t/work"
  (cd "$work/t" && env -i PATH=/usr/bin:/bin HOME=/tmp LC_ALL=C timeout -k 5 "${SUITE_SECONDS:-5400}" perl run_make_tests.pl -srcdir "$src" -make "$1" "${@:3}" < /dev/null > "$2" 2>&1)
}
suite "$OUT/make-linux/make" "$work/linux.log" "$@"
cp "$OUT"/bin-wasm/* "$work/root/bin/"; cp "$OUT/dash-wasm/src/dash" "$work/root/bin/sh"; cp "$OUT/bash-wasm/bash" "$work/root/bin/bash"
cp "$OUT/make-wasm/make" "$work/root/bin/make"
# Some makefiles name the make the suite was given by its path on this computer.
mkdir -p "$work/root$work/root/bin"; cp "$OUT/make-wasm/make" "$work/root$work/root/bin/make"
mount --bind "$work/t" "$work/root$work/t" || exit 1
trap 'umount "$work/root$work/t"' EXIT
# The suite reports what a run leaves in its TMPDIR, where the host keeps its own build while it runs: node is given another.
mkdir "$work/nb"; printf '#!/bin/sh\nTMPDIR=/tmp exec %s "$@"\n' "$(command -v node)" > "$work/nb/node"; chmod +x "$work/nb/node"
PATH="$work/nb:$PATH" bash "$ROOT/libc/orivon/programs/serve/as-linux.sh" "$work/root" "$work/root/bin/make"
suite "$work/root/bin/make" "$work/host.log" "$@"
# A category's line ends with "ok" where all of its tests passed.
passed () { sed -n 's/^\([a-z0-9]*\/[A-Za-z0-9_.-]*\) *\.* *ok .*(\([0-9]*\) passed)$/\1 \2/p' "$1"; }
for side in linux host; do passed "$work/$side.log" > "$work/$side.passed"; grep -E 'Test(s)? .*(Failed|passed)|No Failures' "$work/$side.log" | tail -2 | sed "s/^/$side: /"; done
n=$(wc -l < "$work/linux.passed")
for c in $(cut -d' ' -f1 "$work/linux.passed"); do grep -q "^$c " "$work/host.passed" || echo "FAIL $c"; done
echo "RESULT make tests: $(comm -12 <(cut -d' ' -f1 "$work/linux.passed" | sort) <(cut -d' ' -f1 "$work/host.passed" | sort) | wc -l) of $n categories that pass on Linux pass on the host"
