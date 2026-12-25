#!/bin/bash
# mosquitto 2.0.22: its broker and clients, and the broker tests of test/broker, one at a time.
NAME=mosquitto KIND=fork
URL=http://archive.ubuntu.com/ubuntu/pool/universe/m/mosquitto/mosquitto_2.0.22.orig.tar.xz
SUM=7331714a6da5f863bdf27f38c40926c34172bc074afaaae197ea767e88a63cda
. "$(dirname "$0")/../serve-net/lib.sh"
# The plugins are shared libraries, which a build with fork does not load: their folder is left out.
FLAGS="WITH_TLS=no WITH_CJSON=no WITH_DOCS=no WITH_SHARED_LIBRARIES=no WITH_STATIC_LIBRARIES=yes WITH_PLUGINS=no"
parts () { local side=$1 d; shift; for d in lib apps client src; do make -C "$CACHE/$NAME/$side/$d" -j "$JOBS" "$@" || return 1; done; }
linux () { unpack linux && parts linux $FLAGS; }
host () { unpack host && wasm_env && parts host $FLAGS CC="$CC" CXX="$CXX" AR="$AR"; }
# The tests and their port counts, as test/broker/test.py lists them.
listed () { python3 -I -c 'import re,sys; [print(n, s) for n, s in re.findall(r"\((\d+), \x27\./([^\x27]+\.py)\x27\)", open(sys.argv[1]).read())]' "$CACHE/$NAME/$1/test/broker/test.py"; }
# The tests give a broker two seconds to listen, which one that is compiled as it starts does not always manage on a busy
# computer: they look every half second instead, on both sides. Some need Python's psutil.
suite () {
  sed -i 's/^    delay = 0\.1$/    delay = 0.5/' "$CACHE/$NAME/$1/test/mosq_test.py"
  local side=$1 n script port=$2 ports i log=$CACHE/$NAME/log/$1.results
  : > "$log"; mkdir -p "$log.d"; cd "$CACHE/$NAME/$side/test/broker" || return 1
  while read -r n script; do
    ports=; for i in $(seq "$n"); do ports="$ports $port"; port=$((port + 1)); done
    # shellcheck disable=SC2086
    if timeout -k 5 "${TEST_SECONDS:-90}" "./$script" $ports > "$log.d/$script" 2>&1 < /dev/null; then echo "PASS $script" >> "$log"; else echo "FAIL $script $?" >> "$log"; fi
  done < <(listed "$side" | grep -E "${TESTS:-.}")
  echo "RESULT $(grep -c ^PASS "$log") of $(wc -l < "$log")"
}
test_linux () { suite linux 21000; }
before_test_host () { mirrored; }
test_host () {
  local dir=$CACHE/$NAME/host
  mirrored
  bash "$HERE/as-linux.sh" "$MIRROR" "$dir/src/mosquitto" || return 1
  export ORIVON_HOST_PROCESS=1
  suite host 22000
}
recipe "$@"
