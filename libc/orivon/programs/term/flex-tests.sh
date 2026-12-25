# Every scanner of flex's own tests, written by flex on this computer's Linux and on the host, and compared byte by byte:
# the generator forks its filters and m4 and reads them over pipes. After flex.sh and ../term-tools/m4.sh.
. "$(dirname "$0")/common.sh"
set +e
: "${SHIM:?SHIM names a checkout of orivon-shim}"
src=$OUT/src/flex-2.6.4
work=$OUT/flex-tests
rm -rf "$work"; mkdir -p "$work/linux" "$work/host/bin" "$work/host/usr/bin" "$work/host/tmp" "$work/host/out" "$work/host/t"
cp "$src"/tests/*.l "$src"/tests/*.ll "$work/host/t/" 2> /dev/null
cp "$OUT/flex-wasm/src/flex" "$OUT/bash-wasm/bash" "$work/host/bin/"
cp "$OUT/m4-wasm/src/m4" "$work/host/usr/bin/"
# one.sh <flex> <out folder>: each file's scanner, the messages and the status.
cat > "$work/host/one.sh" <<'EOT'
cd "$2" && for f in "$3"/*; do n=${f##*/}; cp "$f" "$n"; "$1" -t "$n" > "$n.c" 2> "$n.err"; echo "$?" > "$n.status"; rm "$n"; done
EOT
M4=$(command -v m4) bash "$work/host/one.sh" "$OUT/flex-linux/src/flex" "$work/linux" "$work/host/t"
timeout -k 5 600 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/host" --env PATH=/bin --env TMPDIR=/tmp \
  "$work/host/bin/bash" /one.sh /bin/flex /out /t < /dev/null > "$work/host.log" 2>&1
n=0 same=0
for f in "$work"/linux/*.c; do
  t=${f##*/}; t=${t%.c}; n=$((n + 1))
  # The program names itself by the path it was started with.
  if cmp -s "$f" "$work/host/out/$t.c" && cmp -s <(sed 's,^[^:]*flex:,flex:,' "$work/linux/$t.err") <(sed 's,^[^:]*flex:,flex:,' "$work/host/out/$t.err") &&
    cmp -s "$work/linux/$t.status" "$work/host/out/$t.status"; then same=$((same + 1)); else echo "DIFF $t"; fi
done
echo "RESULT flex: $same of $n scanners of its tests come out on the host as on Linux"
