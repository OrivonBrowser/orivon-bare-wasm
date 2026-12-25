#!/bin/bash
# bare.sh [name]...: runs each script of tests/bare/ in native Bare and in bare.wasm and compares what they print and how they end. One line for each,
# then PASS or FAIL. A difference that is known stands in tests/bare/known-differences.txt with its reason; one listed there that is gone fails too.
# BARE_NATIVE: a native bare (without it, the published one of the same version is fetched into build/native). BARE: another program to try.
# JOBS: how many scripts at once (3). Needs SHIM, as scripts/run.sh does.
#
# A first line `// runs: a b` runs a script once with each word as its argument, and in that time zone if the word is one (it has a slash, or is UTC).
# The sidecar runs a script outside any promise and the `bare` command inside one, which shows once Bare.exit() is called, so native Bare starts them
# as the sidecar does. A stack trace is not compared: V8 and QuickJS write the frames in ways of their own.
#
# Intl is the host's, and native Bare has a newer V8 and ICU than Node.js, the host here. So a script named intl* runs in Node.js too, and a line that
# differs from native Bare's is right when it is Node.js's: such lines are counted, and named by LINES_SHOWN=<n>.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); T=$ROOT/tests/bare
export ROOT T BARE=${BARE:-$ROOT/dist/bare.wasm}
: "${SHIM:?SHIM names a checkout of orivon-shim}"
[ -f "$BARE" ] || { echo "no program at $BARE"; echo "bare: FAIL"; exit 1; }
if [ -z "${BARE_NATIVE:-}" ]; then
  version=$(node -p "require('$ROOT/deps.json').libraries.bare.ref.replace(/^v/, '')") host=$(node -p "process.platform + '-' + process.arch")
  BARE_NATIVE=$ROOT/build/native/node_modules/bare-runtime-$host/bin/bare
  [ -x "$BARE_NATIVE" ] || npm i --prefix "$ROOT/build/native" --no-audit --no-fund "bare-runtime-$host@$version" > /dev/null || { echo "bare: FAIL"; exit 1; }
fi
. "$ROOT/tests/program.sh"
native=$(asked native "$BARE_NATIVE") wasix=$(asked wasix "$BARE"); echo "compares $wasix: $BARE"; echo "with $native: $BARE_NATIVE"
RAN="${wasix%%,*} beside ${native%%,*}"
case $RAN in wasix-*" beside "[!w]*) ;; *) echo "bare: FAIL, $RAN"; exit 1 ;; esac
export BARE_NATIVE work; work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
# A core file for each script that ends with abort() is slow to write. A limit of 1 stops the programs that collect them too, and 0 does not.
prlimit --pid $$ --core=1:1 2> /dev/null || ulimit -c 0
cat > "$work/main.js" <<'JS'
Bare.argv.splice(1, 1)
let Module = module.constructor
while (Module.loadSync === undefined) Module = Object.getPrototypeOf(Module)
setImmediate(() => Module.loadSync(`file://${Bare.argv[1]}`, { protocol: module.protocol }))
JS

compare() { # file [argument]
  local file=$1 name out; name=$(basename "${1%.*}")${2:+ $2}; out=$work/${name//[ \/]/-}; mkdir "$out"
  case ${2:-} in */* | UTC) export TZ=$2 ;; esac
  # What an aborting program prints beside Bare's own words is the C library's.
  local plain='/^    at /d; /^Program recieved fatal signal/d; s#file://'$T'/#file:///#g; s#'$T'/#/#g'
  timeout 60 "$BARE_NATIVE" "$work/main.js" "$file" ${2:-} > "$out/native.out" 2> "$out/native.err" < /dev/null; echo "status $?" >> "$out/native.out"
  timeout 120 "$ROOT/scripts/run.sh" --dir "$T" "$BARE" "/$(basename "$file")" ${2:-} > "$out/wasm.out" 2> "$out/wasm.err" < /dev/null; echo "status $?" >> "$out/wasm.out"
  for side in native wasm; do { sed "$plain" "$out/$side.out"; echo '-- stderr'; sed "$plain" "$out/$side.err"; } > "$out/$side"; done
  local why; why=$(awk -v name="$name: " 'index($0, name) == 1 { print substr($0, length(name) + 1) }' "$T/known-differences.txt")
  case $(basename "$file") in intl*)
    { timeout 60 node "$file" 2>&1; echo 'status 0'; echo '-- stderr'; } | sed "$plain" > "$out/node"
    if ! cmp -s "$out/native" "$out/wasm" && awk '
      FILENAME != file { file = FILENAME; which++ }
      { line[which, FNR] = $0; count[which] = FNR }
      END { for (i = 1; i <= count[3]; i++) if (line[3, i] != line[1, i] && line[3, i] != line[2, i]) exit 1; exit count[1] != count[3] || count[2] != count[3] }
    ' "$out/native" "$out/node" "$out/wasm"; then
      echo "same       $name, $(diff "$out/native" "$out/wasm" | grep -c '^>') of its $(wc -l < "$out/wasm") lines as Node.js $(node -p '`${process.versions.node} (V8 ${process.versions.v8}, ICU ${process.versions.icu})`') and not as native"
      [ -z "${LINES_SHOWN:-}" ] || diff "$out/native" "$out/wasm" | head -$LINES_SHOWN | cut -c1-200 | sed 's/^/             /'
      return
    fi
  esac
  if cmp -s "$out/native" "$out/wasm"; then
    [ -z "$why" ] && echo "same       $name" || { echo "same now   $name: take it off the list"; touch "$work/failed"; }
  elif [ -n "$why" ]; then echo "known      $name: $why"
  else
    touch "$work/failed"; echo "DIFFERENT  $name"; diff "$out/native" "$out/wasm" | head -${LINES_SHOWN:-8} | cut -c1-200 | sed 's/^/             /'
  fi
}
export -f compare
{
  for file in "$T"/*.js "$T"/*.mjs; do
    name=$(basename "${file%.*}")
    [ $# = 0 ] || [[ " $* " == *" $name "* ]] || continue
    ways=$(sed -n '1s#^// runs: ##p' "$file")
    if [ -z "$ways" ]; then echo "$file"; else for way in $ways; do echo "$file $way"; done; fi
  done
} | xargs -P "${JOBS:-3}" -L 1 bash -c 'compare "$@"' compare | tee "$work/lines"
[ -s "$work/lines" ] || touch "$work/failed"
echo "$(grep -c ^same "$work/lines") the same, $(grep -c ^known "$work/lines") known differences, $(grep -c ^DIFFERENT "$work/lines") different"
[ -e "$work/failed" ] && { echo "bare: FAIL, $RAN"; exit 1; }
echo "bare: PASS, $RAN"
