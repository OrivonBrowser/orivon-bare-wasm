#!/bin/bash
# series.sh: checks that every patch applies to the pinned source in order, and names each one that does not with its files. git merges two
# branches' patch files without seeing that they touch the same lines, so run it after a merge. Leaves src/wasix-libc as source.sh makes it.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); SRC=$ROOT/src/wasix-libc bad=0
rm -rf "$SRC"; node "$ROOT/scripts/fetch.mjs" --fresh wasix-libc > /dev/null || exit 1
for patch in "$ROOT"/libc/patches/*.patch; do
  if git -C "$SRC" apply --index "$patch" 2> /dev/null; then git -C "$SRC" -c user.name=build -c user.email=build@localhost commit -qm "$(basename "$patch")"
  else bad=1; echo "CLASH $(basename "$patch")"; git -C "$SRC" apply --check "$patch" 2>&1 | grep -v 'patch failed' | sed 's/^/  /'; git -C "$SRC" apply --reject "$patch" > /dev/null 2>&1; find "$SRC" -name '*.rej' | sed "s#^$SRC/#  left: #"; break; fi
done
[ $bad = 0 ] && { ln -s ../../libc/orivon "$SRC/orivon"; echo /orivon >> "$SRC/.git/info/exclude"; echo "series: $(ls "$ROOT/libc/patches" | wc -l) patches apply"; }
exit $bad
