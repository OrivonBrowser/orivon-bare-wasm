# Run by lua.sh in luasocket's test folder, with LUA naming the interpreter: its tests, one line of status each, and the
# last lines of each. The server and client pairs run as one program (tests/pair.lua: fork and exec). Those for a person
# (they reach the network) are left out, and the clients that read lines end when their input does.
run () { name=$1; shift; printf 'hello\nworld\n' | timeout -k 5 120 $LUA "$@" > "$name.log" 2>&1; echo "== $name $?"; grep -vE '^ *(\[C\]|at )|in [0-9.]+s|[0-9]\.[0-9]+s|stack traceback' "$name.log" | tail -4 | sed -E 's/[0-9]{4,5}\t/PORT\t/g; s/0x[0-9a-f]+//g; s/[0-9]+\.[0-9]+s/Ns/g' | cut -c1-160; }
for t in test_bind test_getaddrinfo test_socket_error excepttest urltest stufftest ltn12test mimetest; do run $t $t.lua; done
for p in "testsrvr testclnt" "utestsrvr utestclnt" "udpconnectsrvr udpconnectclnt" "unixstreamsrvr unixstreamclnt" "unixdgramsrvr unixdgramclnt"; do
  set -- $p; rm -f ${TMPROOT:-}/tmp/foo ${TMPROOT:-}/tmp/bar; run $2 pair.lua $1.lua $2.lua
done
run prefork prefork.lua
echo "== posix"; timeout -k 5 120 $LUA posix.lua < /dev/null 2>&1
rm -f ${TMPROOT:-}/tmp/foo ${TMPROOT:-}/tmp/bar
