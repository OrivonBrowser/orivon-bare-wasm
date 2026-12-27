#!/bin/bash
# kit-source.sh <work folder>: libc/kit/make.sh makes no kit from a checkout with a change, since the kit names a commit as its source.
set -u
root=$(cd "$(dirname "$0")/../.." && pwd); work=$(cd "$1" && pwd); failed=0
git clone -q --no-hardlinks --depth 1 "file://$(git -C "$root" rev-parse --show-toplevel)" "$work/copy" || exit 1
cp "$root/libc/kit/make.sh" "$work/copy/libc/kit/make.sh"
git -C "$work/copy" -c user.name=test -c user.email=test@localhost commit -qam "the script as it is" 2> /dev/null
refused () { # refused <what> <words>: make.sh ends with these words, before it asks for a toolchain
  BW_TOOLS=$work/none bash "$work/copy/libc/kit/make.sh" "$work/out" > "$work/said" 2>&1 && { echo "FAIL $1: a kit was made"; failed=1; return; }
  grep -qF -- "$2" "$work/said" && echo "PASS $1" || { echo "FAIL $1: $(head -2 "$work/said")"; failed=1; }
}
refused "a clean checkout goes on to the toolchain" "no toolchain in"
echo "// changed" >> "$work/copy/libc/orivon/core/bottom/host_has.c"
refused "a changed file" "libc/orivon/core/bottom/host_has.c"
git -C "$work/copy" checkout -q -- .
touch "$work/copy/libc/patches/9999-new.patch"
refused "a file that was never added" "libc/patches/9999-new.patch"
exit $failed
