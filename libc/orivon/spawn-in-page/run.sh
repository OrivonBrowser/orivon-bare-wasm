#!/bin/bash
# run.sh <group>...: the cases of cases/<group>.mjs on Linux under Node and in an Orivon tab, compared; PASS or FAIL a group,
# with the ids of its covers line. LINUX=1 stops after Linux. Needs the tab runner's install (ORIVON, KIT).
set -u
here=$(cd "$(dirname "$0")" && pwd); area=${here##*/}; T=${SPAWN_IN_PAGE_TMP:-/tmp/spawn-in-page/run}; mkdir -p $T/linux $T/tab; chmod -R a+rwX $T
cc -O1 -o $T/kid $here/kid.c || exit 1
wasixcc -O2 -o $T/kid.wasm $here/kid.c || exit 1
for g in "$@"; do
  case $g in life|bundlers) continue;; esac
  if grep -q '^// tab only' $here/cases/$g.mjs; then rm -rf $T/tab/$g.*; continue; fi
  rm -rf $T/rs-$g $T/tab/$g.*; mkdir -p $T/rs-$g; chmod 777 $T/rs-$g
  # Node runs as an ordinary user in a session of its own: it signals groups.
  as=(); [ "$(id -u)" != 0 ] || as=(runuser -u orv --)
  (cd $T/rs-$g && timeout -k 5 900 setsid -w "${as[@]}" env -i PATH="$(dirname "$(command -v node)"):/usr/bin:/bin" HOME=$T/rs-$g "$(command -v node)" $here/linux.mjs $g $T/kid $T/rs-$g > $T/linux/$g.out 2> $T/linux/$g.err < /dev/null); echo "linux $g status $? lines $(wc -l < $T/linux/$g.out)"
done
[ "${LINUX:-}" = 1 ] && exit 0
: "${ORIVON:?}" "${KIT:?}"
mkdir -p $ORIVON/test/node-runtime/tabd-spawn-cases
cp $here/page/*.ts $here/page/*.mjs $ORIVON/test/node-runtime/; cp $here/cases/*.mjs $ORIVON/test/node-runtime/tabd-spawn-cases/
(cd $here/cases; i=0; : > /tmp/spawn-in-page/index.mjs; names=; for f in *.mjs; do [ $f = lib.mjs ] && continue; echo "import g$i from './${f}'"; names="$names ${f%.mjs}:g$i,"; i=$((i+1)); done; echo "export const groups = {${names%,} }") > $ORIVON/test/node-runtime/tabd-spawn-cases/index.mjs
run=(node scripts/run/run-headless.mjs npx vitest run --config test/vitest.e2e.config.ts test/node-runtime/tabd-spawn.test.ts test/node-runtime/tabd-spawn-life.test.ts test/node-runtime/tabd-spawn-bundlers.test.ts)
[ "$(id -u)" != 0 ] || { chown -R orv $T/tab; [ -z "${NODE_EXTRA_CA_CERTS:-}" ] || runuser -u orv -- test -r "$NODE_EXTRA_CA_CERTS" || unset NODE_EXTRA_CA_CERTS; run=(runuser -u orv --preserve-environment -- env HOME=/home/orv "${run[@]}"); }
(cd $ORIVON && SPAWN_IN_PAGE_OUT=$T/tab SPAWN_IN_PAGE_KID=$T/kid.wasm SPAWN_IN_PAGE_GROUPS="$*" SPAWN_IN_PAGE_SKIP_ALONE="${SPAWN_IN_PAGE_SKIP_ALONE:-}" timeout -k 5 1600 "${run[@]}" > $T/tab/log 2>&1)
for g in "$@"; do
  case $g in life|bundlers) cat $T/tab/$g.out; continue;; esac
  ids=$(sed -n 's|^// covers: *||p' $here/cases/$g.mjs)
  # A group of its own for the tab alone (what Node has not): every line it prints is a check that says ok.
  if grep -q '^// tab only' $here/cases/$g.mjs; then
    if [ -s $T/tab/$g.out ] && ! grep -qv '^ok ' $T/tab/$g.out && grep -q '^DONE' $T/tab/$g.end; then echo "PASS $area/$g covers $ids"; else echo "FAIL $area/$g covers $ids ($(cat $T/tab/$g.end 2>/dev/null || echo no-run), $(grep -vc '^ok ' $T/tab/$g.out 2>/dev/null) lines differ)"; fi
  elif cmp -s $T/linux/$g.out $T/tab/$g.out && grep -q '^DONE' $T/tab/$g.end 2>/dev/null; then echo "PASS $area/$g covers $ids"; else echo "FAIL $area/$g covers $ids ($(cat $T/tab/$g.end 2>/dev/null || echo no-run), $(diff $T/linux/$g.out $T/tab/$g.out 2>/dev/null | grep -c '^[<>]') lines differ)"; fi
done | tee $T/verdicts
# One line a group in a file of results, the newest verdict, where LANE names one.
[ -n "${LANE:-}" ] || exit 0
keep=$KIT/results/$LANE.txt; touch $keep
while read -r verdict name rest; do sed -i "\| $name |d" $keep; echo "$verdict $name $rest" | sed 's/ ([^()]*lines differ)$//' >> $keep; done < $T/verdicts
