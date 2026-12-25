#!/bin/bash
# source.sh: lays the patched source of the C library in src/wasix-libc: the pinned commit, libc/patches/ in order, and
# libc/orivon/ linked in as its folder orivon/. A tree that is there already is left alone; --fresh makes it again.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd); SRC=$ROOT/src/wasix-libc
[ "${1:-}" = --fresh ] && rm -rf "$SRC"
# A folder of orivon/ that takes sources of its own has a fetch.sh, which leaves alone what is current.
for fetch in "$ROOT"/libc/orivon/*/fetch.sh; do [ ! -f "$fetch" ] || bash "$fetch"; done
[ -e "$SRC/orivon" ] && { echo "wasix-libc: there already"; exit 0; }
node "$ROOT/scripts/fetch.mjs" --fresh wasix-libc
for patch in "$ROOT"/libc/patches/*.patch; do
  git -C "$SRC" apply --index "$patch"
  git -C "$SRC" -c user.name=build -c user.email=build@localhost commit -qm "$(basename "$patch")"
done
ln -s ../../libc/orivon "$SRC/orivon"
echo /orivon >> "$SRC/.git/info/exclude"
echo "wasix-libc: $(ls "$ROOT/libc/patches" | wc -l) patches, $(ls -d "$ROOT"/libc/orivon/*/ | wc -l) folders of orivon/"
