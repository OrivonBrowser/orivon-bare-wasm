#!/bin/bash
# as-linux.sh <root> <program>...: puts a script in the place of each wasm program, so that a program's own test scripts run it
# as they run a native one. <root> is the program's "/" on the host; a path inside it names the same file to both. In the guest
# the script runs the wasm file beside it, which is how one program of a suite starts another.
set -eu
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$1" && pwd); shift
for program in "$@"; do
  # A program wrapped before has its script written again, for this root; a newly linked one is moved aside first.
  wrapped=no; [ ! -f "$program.wasm" ] || [ "$(head -c4 "$program" | tr -d '\0')" = asm ] || wrapped=yes
  [ $wrapped = yes ] || [ "$(head -c4 "$program" | tail -c3)" = asm ] || { echo "$program: not a wasm program"; exit 1; }
  file=$(cd "$(dirname "$program")" && pwd)/$(basename "$program")
  [ $wrapped = yes ] || mv "$file" "$file.wasm"
  # A suite may start its programs with an emptied environment: the script brings the host's checkout and node with it.
  # A program may start another with an environment of its own making (sshd does): the host's root then tells it is
  # inside, since node is not there.
  node=$(command -v node)
  printf '#!/bin/sh\n[ -z "${ORIVON_GUEST:-}" ] && [ -x %s ] || exec "$0.wasm" "$@"\nSHIM=%s NODE=%s exec /bin/bash "%s/run-as.sh" "%s" "%s.wasm" "$0" "$@"\n' "$node" "$SHIM" "$node" "$here" "$root" "$file" > "$file"
  chmod +x "$file"
done
