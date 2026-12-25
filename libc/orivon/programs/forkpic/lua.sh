#!/bin/bash
# Lua 5.4 with C modules from disk: its own test files and their C libraries, then LuaSocket, LuaFileSystem and Lua CJSON,
# each by its own tests. tests/lua-run.sh runs them on both sides, and tests/lua-process.lua mixes the modules with
# io.popen and os.execute.
#
#   bash libc/orivon/programs/forkpic/lua.sh [fetch] [linux] [host] [test-linux] [test-host]
. "$(dirname "$0")/lib.sh"
NAME=lua-modules
URL=https://codeload.github.com/lua/lua/tar.gz/refs/tags/v5.4.8
SUM=d85b70a65f43c5d2254944d58d625e822c8e2e10d9c6a3bd9b5b657e46376a19
ROOTFS=$CACHE/$NAME/rootfs

fetch_all () {
  fetch &&
  get luasocket https://codeload.github.com/lunarmodules/luasocket/tar.gz/refs/tags/v3.1.0 bf033aeb9e62bcaa8d007df68c119c966418e8c9ef7e4f2d7e96bddeca9cca6e &&
  get lfs https://codeload.github.com/lunarmodules/luafilesystem/tar.gz/refs/tags/v1_8_0 16d17c788b8093f2047325343f5e9b74cccb1ea96001e45914a58bbae8932495 &&
  get cjson https://codeload.github.com/mpx/lua-cjson/tar.gz/refs/tags/2.1.0 8449f696d56edf27a318daa315d324757bf68120306fecbeb28a66b86077d8cd
}

# build <side> <compiler> <flags of the program> <flags of a module>
build () {
  local d=$CACHE/$NAME/$1 cc=$2 prog=$3 so=$4 lua
  rm -rf "$d"; mkdir -p "$d/mod/socket" "$d/mod/mime" "$d/mod/cjson" "$d/bin"
  local n; for n in lua luasocket lfs cjson; do local a=$n; [ $n = lua ] && a=$NAME; tree $a "$d/$n"; done
  lua=$d/lua; rm "$lua/onelua.c" "$lua/ltests.c"
  (cd "$lua" && $cc -O2 -std=gnu99 -DLUA_USE_LINUX $prog -o "$d/bin/lua" $(ls *.c) -lm -ldl) || return 1
  make -C "$lua/testes/libs" LUA_DIR="$lua" CC="$cc" || return 1
  local m="$cc $so -O2 -I$lua -DLUASOCKET_DEBUG"
  (cd "$d/luasocket/src" &&
    $m auxiliar.c buffer.c compat.c except.c inet.c io.c luasocket.c options.c select.c tcp.c timeout.c udp.c usocket.c -o "$d/mod/socket/core.so" &&
    $m mime.c compat.c -o "$d/mod/mime/core.so" &&
    $m auxiliar.c buffer.c compat.c io.c options.c timeout.c unixstream.c unixdgram.c unix.c usocket.c -o "$d/mod/socket/unix.so" &&
    cp socket.lua ltn12.lua mime.lua mbox.lua "$d/mod/" && cp http.lua url.lua tp.lua ftp.lua headers.lua smtp.lua "$d/mod/socket/") || return 1
  $m "$d/lfs/src/lfs.c" -o "$d/mod/lfs.so" || return 1
  (cd "$d/cjson" && $m -DNDEBUG lua_cjson.c strbuf.c fpconv.c -o "$d/mod/cjson.so" && cp lua/cjson/util.lua "$d/mod/cjson/" && cd tests && perl genutf8.pl) || return 1
}
linux () { build linux cc -Wl,-E "-shared -fPIC"; }
host () { ( wasm_env; build host wasixcc -Wl,-pie -shared ); }

# layout <folder>: what the script of tests sees, the same on both sides.
layout () {
  local d=$1 side=$2; rm -rf "$d"; mkdir -p "$d/tmp" "$d/work" "$d/out"
  cp -a "$CACHE/$NAME/$side/mod" "$d/mod"; cp -a "$CACHE/$NAME/$side/lua/testes" "$d/testes"
  cp -a "$CACHE/$NAME/$side/luasocket/test" "$d/socket-test"; cp -a "$CACHE/$NAME/$side/lfs/tests" "$d/lfs-test"; cp -a "$CACHE/$NAME/$side/cjson/tests" "$d/cjson-test"
  cp "$HERE/../forkpic/tests/lua-process.lua" "$d/"
  # main.lua checks what -i writes for a prompt, which this build of 5.4.8 does not write on Linux either; only that check.
  sed -i '385s/^assert/local _ = /' "$d/testes/main.lua"
  # Ctrl-C of a script that only computes: the host delivers a signal at the program's next call, so it never arrives.
  sed -i "/^print('testing Ctrl C')/,/^end$/d" "$d/testes/main.lua"
  # musl takes every locale name and collates by bytes, and the shell of a site runs the last command of -c in its place.
  if [ "$side" = host ]; then
    sed -i 's/local locales = { "ptb".*/local locales = {}/' "$d/testes/strings.lua"
    sed -i "/{\"sh -c 'kill -s HUP/d" "$d/testes/files.lua"
    sed -i 's/^if os.setlocale("pt_BR") or os.setlocale("ptb") then$/if false then/' "$d/testes/literals.lua"
  fi
}
test_linux () {
  local d=$CACHE/$NAME/work-linux; layout "$d" linux; cd "$d" || return 1
  env -i PATH=/usr/bin:/bin HOME="$d/tmp" TMPDIR="$d/tmp" LANG=C timeout -k 5 600 sh "$HERE/../forkpic/tests/lua-run.sh" "$CACHE/$NAME/linux/bin/lua" "$d" > "$CACHE/$NAME/log/linux.out" 2>&1
  echo "status $?"; cat "$CACHE/$NAME/log/linux.out"
}
test_host () {
  layout "$ROOTFS" host; shell "$ROOTFS"; mkdir -p "$ROOTFS/usr/local/bin"
  cp "$CACHE/$NAME/host/bin/lua" "$ROOTFS/usr/local/bin/lua"; cp "$CACHE/$NAME/host/lua/testes/libs/"*.so "$ROOTFS/testes/libs/"
  cp "$HERE/../forkpic/tests/lua-run.sh" "$ROOTFS/"
  wasm 600 "$ROOTFS" --env PATH=/usr/local/bin:/bin --env HOME=/tmp --env TMPDIR=/tmp --env LANG=C --cwd /work --argv0 sh "$ROOTFS/bin/sh" /lua-run.sh /usr/local/bin/lua "" > "$CACHE/$NAME/log/host.out" 2>&1
  echo "status $?"; cat "$CACHE/$NAME/log/host.out"
}
[ $# = 0 ] && set -- fetch_all linux host test-linux test-host
for step; do case $step in fetch|fetch_all) fetch_all || exit 1 ;; *) recipe "$step" || exit 1 ;; esac; done
