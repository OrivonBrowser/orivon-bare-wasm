# Uses each program for what it is for, on this computer's Linux in the sandbox of test.sh and on the host, and compares
# step by step. use/<name>.steps holds one shell command a line, run in order in an empty folder.
#   use.sh [name...]    after bash.sh and the programs' recipes
. "$(dirname "$0")/common.sh"
set +e
: "${SHIM:?SHIM names a checkout of orivon-shim}"
[ $# -gt 0 ] || set -- $(ls "$HERE/use" | sed 's/\.steps$//')
mkdir -p "$OUT/use"
for name; do
  # A folder of its own for every run, so nothing has to be cleared first.
  work=$(mktemp -d "$OUT/use/$name.XXXXXX")
  mkdir -p "$work/linux" "$work/root/bin" "$work/root/tmp" "$work/root/etc"; chmod 755 "$work"
  n=0
  { echo 'export LC_ALL=C TZ=UTC0 TERM=xterm; umask 022; mkdir w && cd w'
    while IFS= read -r step; do n=$((n + 1)); printf 'echo "## %s"\n{ %s\n} 2>&1\necho "=$?"\n' $n "$step"; done < "$HERE/use/$name.steps"
  } > "$work/run.sh"
  cp "$work/run.sh" "$work/linux/run.sh"; cp "$work/run.sh" "$work/root/run.sh"
  cp "$OUT"/bin-wasm/* "$work/root/bin/"
  cp "$OUT/bash-wasm/bash" "$work/root/bin/bash"; cp "$OUT/bash-wasm/bash" "$work/root/bin/sh"
  path=/usr/local/bin:/usr/bin:/bin
  [ ! -x "$OUT/$name-linux/$name" ] || path=$OUT/$name-linux:$path
  TEST_ENV="PATH=$path" timeout -k 5 60 bash "$ROOT/libc/test.sh" --run "$work/linux" bash run.sh 2>&1 | head -c 1000000 > "$work/linux.out"
  timeout -k 5 90 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/root" --env PATH=/bin --env HOME=/tmp --env TMPDIR=/tmp \
    "$work/root/bin/bash" /run.sh < /dev/null 2>&1 | head -c 1000000 > "$work/host.out"
  same=0
  for ((i = 1; i <= n; i++)); do
    for side in linux host; do awk -v n="## $i" '$0 == n { on = 1; next } /^## / { on = 0 } on' "$work/$side.out" > "$work/step.$side"; done
    if [ -s "$work/step.host" ] && cmp -s "$work/step.linux" "$work/step.host"; then same=$((same + 1)); else
      echo "  $name step $i: $(sed -n "${i}p" "$HERE/use/$name.steps" | cut -c1-100)"
      diff "$work/step.linux" "$work/step.host" | head -6 | cut -c1-160 | sed 's/^/    /'
    fi
  done
  echo "RESULT use $name: $same of $n steps print on the host what they print on Linux"
done
