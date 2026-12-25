#!/bin/bash
# patch.sh <number> "<subject>": keeps what was changed in src/wasix-libc as libc/patches/<number>-<subject>.patch. The same number again
# writes that patch anew: the change since the patch before it.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd); SRC=$ROOT/src/wasix-libc; N=$1 T=$2
name=$N-$(echo "$T" | tr -cs 'A-Za-z0-9' - | cut -c1-52 | sed 's/-$//').patch
last=$(git -C "$SRC" log -1 --format=%s); case $last in "$N"-*) git -C "$SRC" reset -q --soft HEAD~1 ;; esac
rm -f "$ROOT/libc/patches/$N"-*.patch
git -C "$SRC" add -A
{ echo "Subject: [PATCH] $T"; echo; [ -n "${3:-}" ] && { echo "$3"; echo; }; echo ---; git -C "$SRC" diff --cached --binary; } > "$ROOT/libc/patches/$name"
git -C "$SRC" -c user.name=build -c user.email=build@localhost commit -qm "$name"
echo "$name: $(git -C "$SRC" show --stat --format= HEAD | tail -1)"
