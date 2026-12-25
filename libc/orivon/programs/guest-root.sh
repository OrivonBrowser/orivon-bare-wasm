#!/bin/bash
# guest-root.sh <root> <tree>...: a folder that is the "/" of a program's own tests run wholly on the host: the shell and the
# tools the tests call are WebAssembly, from the build of ../term/ (bash.sh, coreutils.sh and the others; PROG_OUT names
# it), and each <tree> (a source or build folder) lies at the path it has here. A tree may be <from>:<path in the root>.
# As root the run is the user ORIVON_AS (orv), as it is in the sandbox of libc/test.sh: a suite expects an ordinary user.
# A tree that is one file is put into the folder named after the colon.
#   guest_run <root> <seconds> <folder> <command>: runs <command> with that folder as the working one; ends it at its time
#   or at 2 GB. Sourced for that, run for the folder alone.
set -u
guest_root () {
  local root=$1 out tree from to p; shift
  out=${PROG_OUT:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)/build/programs}
  rm -rf "$root"; mkdir -p "$root/bin" "$root/tmp" "$root/etc" 
  cp "$out"/bin-wasm/* "$root/bin/"
  cp "$out/bash-wasm/bash" "$root/bin/bash"; cp "$out/bash-wasm/bash" "$root/bin/sh"
  for p in awk mawk nawk; do cp "$out/bin-wasm/gawk" "$root/bin/$p"; done
  for tree; do
    from=${tree%%:*} to=${tree#*:}
    if [ -f "$from" ]; then mkdir -p "$root$to" && cp "$from" "$root$to/"; continue; fi
    mkdir -p "$root$to" && rsync -a --copy-links --exclude='*.o' --exclude='*.a' --exclude='.deps' "$from/" "$root$to/"
  done
  # A program as-linux.sh put a script in the place of runs as itself in here: a test may copy it elsewhere.
  find "$root" -name '*.wasm' -type f | while IFS= read -r p; do
    [ ! -f "${p%.wasm}" ] || [ "$(head -c 2 "${p%.wasm}")" != '#!' ] || mv -f "$p" "${p%.wasm}"
  done
  [ "$(id -u)" != 0 ] || chown -R "${ORIVON_AS:-orv}" "$root"
}
guest_run () {
  local root=$1 limit=$2 folder=$3 command=$4 pid rss status user=() name
  name=$(id -un)
  if [ "$(id -u)" = 0 ]; then
    name=${ORIVON_AS:-orv}; user=(setpriv --reuid "$name" --regid "$name" --clear-groups --)
  fi
  printf 'export PATH=/bin HOME=/tmp TMPDIR=/tmp LC_ALL=C SHELL=/bin/sh USER=%s LOGNAME=%s; cd %q || exit 125\n%s\n' "$name" "$name" "$folder" "$command" > "$root/orivon.run"
  timeout -k 5 "$limit" ${user[@]+"${user[@]}"} node --experimental-wasm-exnref "${SHIM:?}/scripts/wasix-run.mjs" --dir "$root" --env PATH=/bin --env HOME=/tmp \
    --path /bin/bash --argv0 bash "$root/bin/bash" /orivon.run < /dev/null 2>&1 &
  pid=$!
  while kill -0 $pid 2> /dev/null; do
    sleep 1
    rss=$(ps -o rss= --ppid $pid 2> /dev/null | sort -rn | head -1)
    [ "${rss:-0}" -lt 2097152 ] || { echo "orivon: stopped at 2 GB"; pkill -KILL -P $pid; kill $pid; }
  done
  wait $pid; status=$?
  return $status
}
[ "${BASH_SOURCE[0]}" != "$0" ] || guest_root "$@"
