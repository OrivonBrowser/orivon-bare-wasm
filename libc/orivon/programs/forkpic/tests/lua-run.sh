# lua-run.sh <lua> <root of the layout>: every test of the Lua recipe, one line each. An output is left under out/.
lua=$1 r=$2
export LUA_PATH="$r/mod/?.lua;$r/socket-test/?.lua;;" LUA_CPATH="$r/mod/?.so;;"
say () { name=$1; shift; "$@" > "$r/out/$name" 2>&1; echo "$name $?"; }
in_dir () { dir=$1; shift; cd "$dir" && "$@"; }
say lua-suite in_dir "$r/testes" sh -c "true | env -u LUA_PATH -u LUA_CPATH $lua -W all.lua"
say process in_dir "$r/work" "$lua" "$r/lua-process.lua" "$lua"
say lfs in_dir "$r/lfs-test" "$lua" test.lua
say cjson in_dir "$r/cjson-test" "$lua" -e "unpack = table.unpack" test.lua
for t in excepttest ltn12test mimetest urltest test_getaddrinfo test_socket_error test_bind; do
  say "socket-$t" in_dir "$r/socket-test" "$lua" $t.lua
done
# pair <name> <server> <client>: the server in the background, the client once it listens.
pair () {
  cd "$r/socket-test"
  "$lua" $2 > "$r/out/$1-server" 2>&1 & server=$!
  "$lua" -e 'require("socket").sleep(1)'
  "$lua" $3 > "$r/out/$1" 2>&1; echo "$1 $?"
  kill $server 2> /dev/null; wait $server 2> /dev/null
}
pair socket-tcp testsrvr.lua testclnt.lua
rm -f /tmp/foo
pair socket-unix unixstreamsrvr.lua unixstreamclnt.lua
