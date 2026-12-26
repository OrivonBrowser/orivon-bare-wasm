#!/bin/bash
# pack.sh: BW_MORE=tests/pack builds a second program with one add-on more, and the program itself does not change by it. Needs SHIM, and scripts/build.sh to have run;
# it builds the pack, with BW_SYSROOTS and BW_JOBS as the first build had them.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); PACK=$ROOT/tests/pack
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; failed=0
check() { if [ "$2" = "$3" ]; then echo "$1: ok"; else failed=1; echo "$1: wrong"; diff <(echo "$2") <(echo "$3") | head -20; fi; }
run() { timeout 120 "$ROOT/scripts/run.sh" "$@" 2> "$work/err"; }

before=$(sha256sum < "$ROOT/dist/bare.wasm")
BW_MORE=$PACK bash "$ROOT/scripts/build.sh" > "$work/build.log" 2>&1 || { tail -30 "$work/build.log"; echo "pack: FAIL"; exit 1; }
check "the program's bytes" "$before" "$(sha256sum < "$ROOT/dist/bare.wasm")"
check "linked into the pack" "$( (run "$ROOT/dist/bare.wasm" --linked; echo pack-hello@1.0.0) | sort)" "$(run "$PACK/dist/bare.wasm" --linked | sort)"
node "$ROOT/tests/lay-modules.mjs" "$work" pack-hello > /dev/null
echo "console.log(require('pack-hello'))" > "$work/ask.js"
check "the added add-on" "hello from a pack" "$(run --dir "$work" "$PACK/dist/bare.wasm" /ask.js)"
check "dist/linked.json" "$(sha256sum "$PACK/dist/bare.wasm" | cut -d' ' -f1)" "$(node -p "require('$PACK/dist/linked.json').sha256")"
check "dist/packages" "yes" "$([ -f "$PACK/dist/packages/pack-hello/binding.js" ] && [ -f "$PACK/dist/packages/bare-fs/package.json" ] && echo yes)"
check "the notices" "3" "$(grep -cE '^## (add-on pack-hello@1.0.0|add-on bare-fs@|What libraries.sh of the pack built)' "$PACK/dist/THIRD-PARTY-NOTICES")"
# And back: a build without BW_MORE has no pack left in it.
bash "$ROOT/scripts/build.sh" > "$work/back.log" 2>&1 || { tail -30 "$work/back.log"; failed=1; }
check "the program's bytes, built without a pack again" "$before" "$(sha256sum < "$ROOT/dist/bare.wasm")"
[ $failed = 0 ] && echo "pack: PASS" || echo "pack: FAIL"
exit $failed
