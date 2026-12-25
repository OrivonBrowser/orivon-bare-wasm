#!/bin/bash
# compile.sh: compiles every C file of this group's add-ons, unpatched, for the sysroot of scripts/env.sh. PASS or FAIL last.
# Needs src/<add-on> (scripts/fetch.mjs) and, in UV_INCLUDE and BARE_INCLUDE, the headers of libuv for WASIX and of Bare.
cd "$(dirname "$0")/../.." || exit 1
. scripts/env.sh
[ -n "${SYSROOTS:-}" ] && export WASIXCC_SYSROOT_PREFIX=$SYSROOTS
: "${UV_INCLUDE:?the include folder of libuv}" "${BARE_INCLUDE:?the include folder of bare-headers}"
export OUT=build/sysaddons; mkdir -p $OUT
files=$(cd src && { ls -d bare-{fs,os,posix,tty,signals,subprocess,thread,channel,broadcast-channel,inspector,repl} | sed 's|$|/binding.c|'; printf 'fs-native-extensions/%s\n' binding.c src/posix.c src/linux.c src/shared.c; })
n=$(echo "$files" | wc -l)
echo "$files" | xargs -P4 -I{} bash -c 'f={}; o=$OUT/${f//\//_}.o
  wasixcc -std=gnu11 -D_GNU_SOURCE -I$UV_INCLUDE -I$BARE_INCLUDE -Isrc/fs-native-extensions/include -Isrc/${f%%/*} -c src/$f -o $o > ${o%.o}.log 2>&1 && echo "ok $f" || echo "not ok $f: $(grep -m1 error: ${o%.o}.log)"' | sort > $OUT/result
cat $OUT/result
[ "$(grep -c '^ok ' $OUT/result)" = "$n" ] && echo PASS || echo FAIL
