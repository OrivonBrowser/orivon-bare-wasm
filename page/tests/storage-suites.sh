#!/bin/bash
# storage-suites.sh [package]...: each package's own test suite in Node 24, natively and over the page's stand-ins for rocksdb-native and
# fs-native-extensions, file by file. Needs SHIM, page/storage/lay.sh and the network (npm, and GitHub for the tests a package does not
# publish). The tests that fail over the stand-ins are printed.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); B=$ROOT/build/storage-tests
mkdir -p "$B"
ALL="rocksdb-native fs-native-extensions device-file hypercore-storage corestore hypercore hyperbee localdrive hyperdrive"
declare -A PIN=([rocksdb-native]=3.21.2 [fs-native-extensions]=1.6.0 [device-file]=2.3.1 [hypercore-storage]=3.6.0 [corestore]=7.16.1 [hypercore]=11.43.2 [hyperbee]=2.27.3 [localdrive]=2.2.2 [hyperdrive]=13.3.4)

lay() { # <name>
  local d=$B/$1 version=${PIN[$1]} repo
  [ -e "$d/.laid" ] && return
  rm -rf "$d"; mkdir -p "$d"
  repo=$(npm view "$1@$version" repository.url | sed -E 's#^(git\+)?(https|ssh)://(git@)?github.com/##; s#\.git$##')
  curl -sSfL "https://codeload.github.com/$repo/tar.gz/refs/tags/v$version" | tar xz -C "$d" --strip-components=1 || return 1
  (cd "$d" && npm i --no-audit --no-fund --ignore-scripts --legacy-peer-deps > npm.log 2>&1) || return 1
  # Every copy of the two packages in this tree answers to the same stand-in when PAGE is set.
  for native in rocksdb-native fs-native-extensions; do
    for found in $( [ "$1" = "$native" ] && echo "$d"; find "$d/node_modules" -type d -name "$native" ); do
      [ -f "$found/binding.js" ] || continue
      # The suite of the package itself needs its published build, which the repository does not hold.
      if [ ! -d "$found/prebuilds" ]; then
        curl -sSfL "$(npm view "$native@${PIN[$native]}" dist.tarball)" | tar xz -C "$found" --strip-components=1 package/prebuilds || return 1
      fi
      mv "$found/binding.js" "$found/binding.native.js"
      echo "module.exports = process.env.PAGE ? require('$ROOT/page/tests/binding-$native.cjs') : require('./binding.native.js')" > "$found/binding.js"
    done
  done
  touch "$d/.laid"
}

tests_of() { (cd "$B/$1" && { ls test/*.js 2>/dev/null || ls test.js; } | grep -v '/all.js$\|helpers\|/fixtures' ); }

run() { # <name> <mode> <file>
  local log=$B/$1-$2-$(echo "${3%.js}" | tr / _).log status
  (cd "$B/$1" && case $2 in
    native) timeout 600 node "$3" ;;
    page) PAGE=1 timeout 600 node --no-warnings "$3" ;;
  esac) > "$log" 2>&1
  status=$?
  echo "$1 $3 $2: status $status $(grep -E '^# (tests|asserts) =' "$log" | tr '\n' ' ')"
  grep -E '^ *not ok [0-9]+ - ' "$log" | grep -v '^ ' | sed 's/ # time.*//' | sed 's/^/    /' | head -20
}

[ $# -gt 0 ] || set -- $ALL
for name in "$@"; do
  lay "$name" || { echo "$name: not laid out"; continue; }
  for file in $(tests_of "$name"); do
    for mode in native page; do run "$name" "$mode" "$file"; done
  done
done
