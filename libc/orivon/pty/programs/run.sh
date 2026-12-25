# run.sh <script>: <script> names a program in its first line, "# program: <path under build/pty-programs-$kind> [args]",
# with {kind} for linux or wasm. Both are driven by drive.c and their screens compared. SHIM and env.sh as for test.sh.
. "$(dirname "$0")/common.sh"
here=$(cd "$(dirname "$0")" && pwd)
work=$OUT/drive; mkdir -p "$work/host"
cc -D_GNU_SOURCE -O1 -w "$here/drive.c" -o "$work/drive-linux" -lutil
( wasm_env; WASIXCC_RUN_WASM_OPT=yes wasixcc -D_GNU_SOURCE -O1 -w "$here/drive.c" -o "$work/drive.wasm" )
for script in "$@"; do
  read -r _ _ program args < "$script"
  name=$(basename "$script" .keys)
  cp "$script" "$work/host/script"
  linux=${program//\{kind\}/linux} wasm=${program//\{kind\}/wasm}
  base=$(basename "$linux"); cp "$OUT/$wasm" "$work/host/$base"
  (cd "$work/host" && TERMINFO=/nowhere timeout 90 "$work/drive-linux" script "$OUT/$linux" $args < /dev/null) > "$work/$name.linux" 2>&1
  timeout 90 node "$SHIM/scripts/wasix-run.mjs" --dir "$work/host" "$work/drive.wasm" /script "/$base" $args < /dev/null > "$work/$name.host" 2> "$work/$name.err"
  if cmp -s "$work/$name.linux" "$work/$name.host"; then echo "SAME $name"; else echo "DIFF $name"; diff "$work/$name.linux" "$work/$name.host" | head -${LINES_SHOWN:-12} | cut -c1-240; grep -v '^ *at ' "$work/$name.err" | head -5 | cut -c1-240; fi
done
