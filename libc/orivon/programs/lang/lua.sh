#!/bin/bash
# Lua 5.4 with C modules, and its test suite (which loads them with require). lua.sh linux|wasm|test-linux|test-host
# The build with our library is the one with shared libraries, as `make linux` needs dlopen.
. "$(dirname "$0")/common.sh"
V=5.4.8

lua_fetch () {
  [ -f "$OUT/src/lua-$V/testes/all.lua" ] || fetch https://github.com/lua/lua/archive/refs/tags/v$V.tar.gz d85b70a65f43c5d2254944d58d625e822c8e2e10d9c6a3bd9b5b657e46376a19
}

# The tag's sources lie flat, with the tests in testes/: the interpreter is every .c file but the one that includes them all.
build () {
  local dir=$1; shift
  lua_fetch; rm -rf "$dir"; mkdir -p "$dir/lua"; cp -a "$OUT/src/lua-$V"/*.[ch] "$dir/lua"; cp -a "$OUT/src/lua-$V/testes" "$dir/tests"
  rm "$dir/lua/onelua.c" "$dir/lua/ltests.c"
  [ "$(id -u)" != 0 ] || chown -R orv "$dir"
  # main.lua checks what -i writes for a prompt, which this build of 5.4.8 does not write on Linux either; only that check.
  sed -i '385s/^assert/local _ = /' "$dir/tests/main.lua"
  # Ctrl-C of a script that only computes: the host delivers a signal at the program's next call, so it never arrives.
  sed -i "/^print('testing Ctrl C')/,/^end$/d" "$dir/tests/main.lua"
}

linux () {
  local dir=$OUT/lua-linux; build "$dir"
  sandbox "$dir" sh -c "cd lua && cc -O2 -std=gnu99 -DLUA_USE_LINUX -Wl,-E -o lua *.c -lm -ldl > ../make.log 2>&1 && make -C ../tests/libs LUA_DIR=../../lua > ../libs.log 2>&1" || { grep -m8 -E 'error|\*\*\*' "$dir/make.log" "$dir/libs.log"; return 1; }
}

wasm () {
  local dir=$OUT/lua-wasm; build "$dir"; wasm_env_file
  # musl takes every locale name and collates by bytes, on Linux too: the check that a Portuguese locale orders words cannot pass.
  sed -i 's/local locales = { "ptb".*/local locales = {}/' "$dir/tests/strings.lua"
  # The shell a site is given is dash 0.5.13, which runs the last command of -c in its own place, so the signal is the shell's.
  sed -i "/{\"sh -c 'kill -s HUP/d" "$dir/tests/files.lua"
  sed -i 's/^if os.setlocale("pt_BR") or os.setlocale("ptb") then$/if false then/' "$dir/tests/literals.lua"
  sandbox "$dir" sh -c ". '$OUT/wasm-env.sh' && export WASIXCC_PIC=yes WASIXCC_WASM_EXCEPTIONS=yes && cd lua && wasixcc -O2 -std=gnu99 -DLUA_USE_LINUX -Wl,-pie -o lua *.c -lm -ldl > ../make.log 2>&1 && make -C ../tests/libs LUA_DIR=../../lua CC=wasixcc > ../libs.log 2>&1" ||
    { grep -m8 -E 'error|undefined|\*\*\*' "$dir/make.log" "$dir/libs.log" | cut -c1-200; return 1; }
  mkdir -p "$dir/root/usr/local/bin" "$dir/root/tmp"; cp "$dir/lua/lua" "$dir/root/usr/local/bin/lua"; cp -a "$dir/tests" "$dir/root/tests"
}

test_linux () {
  local dir=$OUT/lua-linux
  sandbox "$dir/tests" sh -c "true | timeout -k 5 600 '$dir/lua/lua' -W all.lua" > "$dir/test.log" 2>&1; echo "status $?"; tail -5 "$dir/test.log"
}

test_host () {
  local dir=$OUT/lua-wasm
  : "${SHIM:?SHIM names a checkout of orivon-shim}"
  true | timeout -k 5 900 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$dir/root" --env HOME=/tmp --env PATH=/usr/local/bin:/bin --env TMPDIR=/tmp --env LANG=C --cwd /tests \
    --argv0 /usr/local/bin/lua "$dir/root/usr/local/bin/lua" -W all.lua > "$dir/test.log" 2>&1; echo "status $?"; tail -8 "$dir/test.log" | cut -c1-200
}

step=${1:?lua.sh linux|wasm|test-linux|test-host}; shift
case $step in linux) linux ;; wasm) wasm ;; test-linux) set +e; test_linux ;; test-host) set +e; test_host ;; *) exit 64 ;; esac
