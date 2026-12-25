#!/bin/bash
# Lua 5.4 with luasocket and luaposix built in, and their tests. lua.sh linux|wasm|test-linux|test-host
# A Linux Lua loads a C module with dlopen; a program with fork() cannot, so both builds link the modules in and name them
# in package.preload (preload.sh writes that file; no source is changed).
. "$(dirname "$0")/../lang2/common.sh"
MINE=$ROOT/libc/orivon/programs/lang-perl
V=5.4.7 LUA_SUM=5c39111b3fc4c1c9e56671008955a1730f54a15b95e1f1bd0752b868b929d8e3

sources () {
  fetch https://codeload.github.com/lua/lua/tar.gz/refs/tags/v$V "$LUA_SUM"
  fetch https://codeload.github.com/lunarmodules/luasocket/tar.gz/refs/tags/v3.1.0 bf033aeb9e62bcaa8d007df68c119c966418e8c9ef7e4f2d7e96bddeca9cca6e
  fetch https://codeload.github.com/luaposix/luaposix/tar.gz/refs/tags/v36.3 82cd9a96c41a4a3205c050206f0564ff4456f773a8f9ffc9235ff8f1907ca5e6
}

# What luaposix's specs need: specl and the Lua libraries it stands on, lyaml and libyaml.
spec_fetch () { # spec_fetch <repository> <commit> <sha256>
  fetch https://codeload.github.com/$1/tar.gz/$2 $3 ${1#*/}-$2.tar.gz
}
spec_sources () { # spec_sources <folder of the build>
  local dir=$1 a
  spec_fetch gvvaughan/specl 6be00c5cdcb747d329537caf8b33c97a46f1b77c 753332e1b85d25fc474c9222333569100250a7a51ea6171af5f08dc556ebcdd7
  spec_fetch lua-stdlib/_debug c4d6cd6b65488cd906ff67693dae0b0050e60566 1fd3b3550d5da3ae5b1203de4285d66a786658f25823467a58e4663f14b89cca
  spec_fetch lua-stdlib/functional 85934a1e921bc16f09b23c0f02b2ded04bf32466 e86a82762ae83aa88ca99df810028fcc6139bde4d29f6c3600c9d8bd1ffabb43
  spec_fetch lua-stdlib/normalize f3e8d7639d62cebe18829f6e1284f9e4faeb78a6 51976aca64c1c850b7f8a83f0d087b673d9dee0b42980fd18c3213df914d14b8
  spec_fetch lua-stdlib/prototype cece9b3a18081c0056d3d7cf3d378475045fa884 3e9a324309fd718f8fd83262de108a99b0d09ff652b68f3c56ed575acee30a04
  spec_fetch lua-stdlib/strict 7ae9d9879325caf273a7c9783a8ee69df9c37283 8a30e85ef928dfc188e091b00376e18a30f5a8861b9dc051c3cd43ad20714bd9
  spec_fetch gvvaughan/typecheck d360a08d3f89f81b6bd6bd13745ed54aaecb5639 6056a1d54b8a3843678e2ec805f10873c07a1fd6a5e3f6dbd5babfff8f02e32d
  spec_fetch gvvaughan/optparse 08b6e9ba4723c3c3455784cc37385e6e7a559a4a 5978cf115d6f5c1fca177b06c92784dab119657b8f6391e4c094c4d6a83c3bf1
  spec_fetch gvvaughan/lyaml 1afb1f870ae486097f79586502f4254d6074afcb 74f347f16514a6c70ec22bfaf0e4e0de87a0d434191111642560de93ab312efc
  spec_fetch yaml/libyaml 2c891fc7a770e8ba2fec34fc6b545c672beb37e6 77987051b6f5bee8ba472f1efbe0053663a58d8d3e7a2f0f4a27d178adbf8844
  spec_fetch stevedonovan/LuaMacro 7b52dcd5a3ae68c0dcc6263ab1ad6e1d41855159 f4dd4c018f543b4dd83156655feeffffcabd13a65b4acd7ec885591667fe2d70
  cp -a "$OUT"/src/LuaMacro-7b52*/macro.lua "$OUT"/src/LuaMacro-7b52*/macro "$dir/lib/"
  spec_fetch roberto-ieru/LPeg 73a96935337d78d0e1015d7ccce6cf7470c192c4 5804b3ddddf840ab97f540f2f754ffc0857bc9a7f98b51470504a435a0a6c10d
  cp -a "$OUT"/src/LPeg-73a9* "$dir/lpeg"
  cp -a "$OUT"/src/libyaml-2c89* "$dir/libyaml"; cp -a "$OUT"/src/lyaml-1afb* "$dir/lyaml"; cp -a "$OUT"/src/specl-6be0* "$dir/specl"
  for a in _debug-c4d6 functional-8593 normalize-f3e8 prototype-cece strict-7ae9 typecheck-d360 optparse-08b6 specl-6be0 lyaml-1afb; do cp -a "$OUT"/src/$a*/lib/. "$dir/lib/"; done
  sed 's/@version@/dev/g' "$dir/specl/lib/specl/version.lua.in" > "$dir/lib/specl/version.lua"
}

# build <folder> <compiler>: <folder>/lua with its modules, and <folder>/lib the Lua half of the modules.
build () {
  local dir=$1 cc=$2; sources; rm -rf "$dir"; mkdir -p "$dir/obj" "$dir/lib/socket" "$dir/lib/posix"
  cp -a "$OUT/src/lua-$V" "$dir/lua-src"; cp -a "$OUT/src/luasocket-3.1.0" "$dir/luasocket"; cp -a "$OUT/src/luaposix-36.3" "$dir/luaposix"
  cp "$dir/luasocket/src/"{socket,mime,ltn12}.lua "$dir/lib/"
  cp "$dir/luasocket/src/"{ftp,headers,http,smtp,tp,url,mbox}.lua "$dir/lib/socket/"
  cp "$dir/luaposix/lib/posix/"*.lua "$dir/lib/posix/"
  spec_sources "$dir"
  sed 's/@PACKAGE_STRING@\|@package@ @version@\|\$package\/\$version\|@VERSION@/luaposix 36.3/g' "$dir/luaposix/lib/posix/version.lua.in" > "$dir/lib/posix/version.lua"
  own "$dir"
}
linux () { build "$OUT/lua-linux" cc; sandbox "$OUT/lua-linux" sh -c "CC=cc LIBS=-lcrypt bash '$MINE/lua-build.sh' > make.log 2>&1" || first_errors "$OUT/lua-linux/make.log"; }
wasm () {
  wasm_env_file; build "$OUT/lua-wasm" wasixcc
  in_wasm "$OUT/lua-wasm" "export WASIXCC_RUN_WASM_OPT=yes; CC=wasixcc bash '$MINE/lua-build.sh' > make.log 2>&1" || first_errors "$OUT/lua-wasm/make.log"
}
# Lua's own suite, one file at a time so one failure does not hide the rest, with the globals all.lua sets for _U (a system
# it was not written on). heavy.lua fills the memory of the computer and is left out.
each () { # each <lua> <log>: in the testes folder
  printf 'for f in *.lua; do case $f in all.lua|tracegc.lua|heavy.lua) continue ;; esac; if timeout -k 5 600 %s -e "_U=true _soft=true _port=true _nomsg=true" $f > ../$f.log 2>&1; then echo "ok $f"; else echo "FAIL $f"; tail -4 ../$f.log | head -2; fi; done > ../%s 2>&1' "$1" "$2"
}
test_linux () {
  local dir=$OUT/lua-linux; cp -a "$OUT/src/lua-$V/testes" "$dir/"; own "$dir"
  sandbox "$dir/testes" sh -c "$(each ../lua suite.log)"; cat "$dir/suite.log" | cut -c1-200
}
test_host () {
  local dir=$OUT/lua-wasm; cp -a "$OUT/src/lua-$V/testes" "$dir/"; own "$dir"
  sandbox "$dir/testes" sh -c "export HOSTRUN_ROOT='$dir' SHIM='$SHIM'; $(each "'$HERE/hostrun' '$dir/lua'" suite.log)"; cat "$dir/suite.log" | cut -c1-200
}
# luasocket's tests and the programs of tests/, whose output is the same on both.
sockets () { # sockets <folder of the build>
  local dir=$1; rm -rf "$dir/sockettest" "$dir/tmp/foo" "$dir/tmp/bar"; cp -a "$dir/luasocket/test" "$dir/sockettest"; cp "$MINE/tests/"*.lua "$MINE/socket-tests.sh" "$dir/sockettest/"; own "$dir"
}
sockets_linux () { local dir=$OUT/lua-linux; sockets "$dir"; sandbox "$dir/sockettest" sh -c "LUA_PATH='$dir/lib/?.lua;./?.lua;;' LUA='$dir/lua' bash socket-tests.sh" > "$dir/sockets.log"; }
sockets_host () {
  local dir=$OUT/lua-wasm; sockets "$dir"
  sandbox "$dir/sockettest" sh -c "export HOSTRUN_ROOT='$dir' SHIM='$SHIM' LUA_PATH='/lib/?.lua;./?.lua;;'; TMPROOT='$dir' LUA='$HERE/hostrun $dir/lua' bash socket-tests.sh" > "$dir/sockets.log"
}
# luaposix's own specs, run by specl from the folder of luaposix, on both. One file at a time: run together, what
# spec_helper defines is lost. specs.log holds each file's summary and the names of its failed examples.
specs_path () { echo "LUA_PATH='$1/lib/?.lua;$1/lib/?/init.lua;;'"; }
specs_loop () { # specs_loop <lua command> <specl>
  echo "for f in spec/*_spec.yaml; do echo \"== \$f\"; $1 $2 --color=no \$f > ../one.log 2>&1; grep -a '^- ' ../one.log | grep -av PENDING; tail -n 1 ../one.log; done"
}
specs_linux () {
  local dir=$OUT/lua-linux; own "$dir"
  sandbox "$dir/luaposix" sh -c "export PATH='$dir':\$PATH LUA='$dir/lua' $(specs_path "$dir"); $(specs_loop "timeout -k 5 200 '$dir/lua'" "'$dir/specl/bin/specl'")" > "$dir/specs.log" 2>&1
  grep -c '^- ' "$dir/specs.log"
}
specs_host () {
  local dir=$OUT/lua-wasm; own "$dir"; host_env "$dir"
  # The specs run shell commands: BusyBox (../serve/busybox.sh fetch host) is the program's /bin/sh.
  local bb=$ROOT/build/programs/busybox/host/busybox applet
  [ -f "$bb" ] || { echo "lua.sh specs: build $bb first" >&2; return 1; }
  mkdir -p "$dir/bin" "$dir/usr/bin" "$dir/tmp"
  for applet in sh env cat echo rm rmdir mkdir touch ls true false pwd printf head; do cp "$bb" "$dir/bin/$applet"; done; cp "$bb" "$dir/usr/bin/env"
  own "$dir"
  sandbox "$dir/luaposix" sh -c "export HOSTRUN_ROOT='$dir' SHIM='$SHIM' HOSTRUN_SECONDS=200 HOSTRUN_NODE=$(command -v node) LUA=/lua PATH=/:/bin:/usr/bin $(specs_path ''); $(specs_loop "'$HERE/hostrun' '$dir/lua'" /specl/bin/specl)" > "$dir/specs.log" 2>&1
  grep -c '^- ' "$dir/specs.log"
}
case ${1:-} in specs) set +e; specs_linux; specs_host; diff "$OUT/lua-linux/specs.log" "$OUT/lua-wasm/specs.log"; exit ;; esac
case ${1:-} in test-sockets) set +e; sockets_linux; sockets_host; diff "$OUT/lua-linux/sockets.log" "$OUT/lua-wasm/sockets.log"; echo "differences: $?"; exit ;; esac
steps "$@"
