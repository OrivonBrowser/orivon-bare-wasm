#!/bin/bash
# OpenSSH 10.0p1: ssh, sftp and sshd as an ordinary user, with its own tests.
NAME=openssh URL=https://cdn.openbsd.org/pub/OpenBSD/OpenSSH/portable/openssh-10.0p1.tar.gz KIND=fork
SUM=021a2e709a0edf4250b1256bd5a9e500411a90dddabea830ed59cef90eb9d85c
. "$(dirname "$0")/lib.sh"
linux () { auto_linux; }
host () { auto_host --with-ssl-dir="$WASM_DEPS" --with-zlib="$WASM_DEPS" --disable-strip; }
# What it is used for, with its own client and server as an ordinary user: key login, a command and its status, a terminal,
# files by sftp and scp, much data both ways, a forwarded port, and the server started by the client (ProxyCommand).
# Its regression suite restarts the server by signals from this computer, which the host's programs cannot take.
run_tests () {
  local dir=$CACHE/$NAME/$SIDE port=$1 t=$CACHE/$NAME/$SIDE/use user; user=$(id -un)
  cd "$dir" || return
  rm -rf "$t" && mkdir -p "$t" || return
  "$dir/ssh-keygen" -q -t ed25519 -N "" -f "$t/host" && "$dir/ssh-keygen" -q -t ed25519 -N "" -f "$t/id" && cp "$t/id.pub" "$t/authorized" || return
  cat > "$t/sshd_config" <<EOC
Port $port
ListenAddress 127.0.0.1
HostKey $t/host
AuthorizedKeysFile $t/authorized
PidFile $t/pid
StrictModes no
UsePAM no
SshdSessionPath $dir/sshd-session
SshdAuthPath $dir/sshd-auth
Subsystem sftp $dir/sftp-server
EOC
  grep -q UsePAM "$dir/sshd_config" 2> /dev/null || sed -i /UsePAM/d "$t/sshd_config"
  cat > "$t/ssh_config" <<EOC
Host *
  IdentityFile $t/id
  IdentitiesOnly yes
  UserKnownHostsFile $t/known
  StrictHostKeyChecking accept-new
  BatchMode yes
EOC
  local run="$dir/ssh -F $t/ssh_config -p $port $user@127.0.0.1"
  local copy="-F $t/ssh_config -P $port"
  "$dir/sshd" -D -e -f "$t/sshd_config" > "$t/sshd.log" 2>&1 & local server=$!
  listening tcp "$port" && {
    check "a command over key login, and its status" bash -c "out=\$($run 'echo ok; exit 7'); [ \$? = 7 ] && [ \"\$out\" = ok ]"
    check "a terminal" bash -c "$run -tt 'tty; test -t 0 && echo on-a-terminal' | grep -q on-a-terminal"
    seq 1 300000 > "$t/big"
    check "much data into a command" bash -c "[ \"\$($run wc -l < $t/big | tr -d ' ')\" = 300000 ]"
    check "much data out of a command" bash -c "$run cat $t/big | cmp - $t/big"
    check "sftp put and get" bash -c "printf 'put $t/big $t/put\nget $t/put $t/got\n' | $dir/sftp -q -S $dir/ssh $copy -b - $user@127.0.0.1 && cmp $t/big $t/put && cmp $t/big $t/got"
    check "scp" bash -c "$dir/scp -q -S $dir/ssh $copy $t/big $user@127.0.0.1:$t/scp && cmp $t/big $t/scp"
    # Not with -f: the host's runner ends only when every process has, so the shell would wait out the forwarding.
    check "a forwarded port" bash -c "$run -o ExitOnForwardFailure=yes -L $((port + 1)):127.0.0.1:$port sleep 60 & sleep 20; $dir/ssh-keyscan -T 30 -p $((port + 1)) 127.0.0.1 2> /dev/null | grep -q ssh-ed25519; s=\$?; kill %1; exit \$s"
    check "the server started by the client" bash -c "$run -o 'ProxyCommand=$dir/sshd -i -f $t/sshd_config' echo proxied | grep -qx proxied"
    check "a wrong key refused" bash -c "! $dir/ssh -F none -i $t/host -o IdentitiesOnly=yes -o BatchMode=yes -o UserKnownHostsFile=$t/known -p $port $user@127.0.0.1 true"
  }
  kill $server 2> /dev/null; wait $server
  checked || { tail -20 "$t/sshd.log"; return 1; }
}
test_linux () { SIDE=linux run_tests 15701; }
before_test_host () { mirrored "$CACHE/$NAME/host"; }
test_host () {
  export SHELL=/bin/sh
  bash "$HERE/as-linux.sh" "$CACHE/$NAME/mirror" $(for p in ssh sshd sshd-session sshd-auth sftp sftp-server scp ssh-keygen ssh-keyscan; do echo "$CACHE/$NAME/host/$p"; done) &&
    SIDE=host run_tests 15711
}
# Its regression suite (regress/) wholly inside the host: shell, tools, client and server are one family, so the scripts
# restart and signal their daemons as they do on Linux. PROG_OUT names the tools of ../term/ (../guest-root.sh).
# The security-key tests need a plugin built as a shared library, which a build with fork cannot make (GAPS).
# REGRESS_TESTS picks scripts (all of LTESTS otherwise), TEST_SECONDS bounds each; results in regress.results.
before_test_regress () { :; }
test_regress () {
  local dir=$CACHE/$NAME/host root=$CACHE/$NAME/regress-root t obj status out=$CACHE/$NAME/regress.results
  obj=$dir/regress
  (wasm_env && cd "$dir" && make -j "$JOBS" regress-prep regress/modpipe regress/timestamp regress/netcat regress/check-perm regress/mkdtemp regress/setuid-allowed) > "$CACHE/$NAME/log/regress-binaries.log" 2>&1 || return
  . "$HERE/../guest-root.sh" && guest_root "$root" "$dir:$dir" || return
  : > "$out"; mkdir -p "$out.d"
  local env="OBJ=$obj BUILDDIR=$dir SRC=$dir/regress PATH=$dir:/bin TEST_SHELL=sh EGREP='grep -E' TEST_ENV=MALLOC_OPTIONS= TEST_MALLOC_OPTIONS="
  for t in ssh:SSH sshd:SSHD sshd-session:SSHD_SESSION sshd-auth:SSHD_AUTH ssh-agent:SSHAGENT ssh-add:SSHADD ssh-keygen:SSHKEYGEN \
           ssh-keyscan:SSHKEYSCAN ssh-pkcs11-helper:SSHPKCS11HELPER ssh-sk-helper:SSHSKHELPER sftp:SFTP sftp-server:SFTPSERVER scp:SCP; do
    env+=" TEST_SSH_${t#*:}=$dir/${t%:*}"
  done
  for t in ${REGRESS_TESTS:-$(sed -n '/^LTESTS=/,/^$/p' "$obj/Makefile" | tr -d '\\' | sed 's/^LTESTS=//')}; do
    guest_run "$root" ${TEST_SECONDS:-600} "$obj" "env $env sh $obj/test-exec.sh $obj $obj/$t.sh" > "$out.d/$t.log" 2>&1; status=$?
    # A script that left a process behind (a remote sleep) has passed: the run alone waits for it.
    [ $status != 124 ] || ! tail -n 3 "$out.d/$t.log" | grep -q '^ok ' || status=0
    echo "$status $t" >> "$out"
  done
  awk '{ n[$1 == 0 ? "pass" : "fail"]++ } END { printf "RESULT regress: %d pass, %d fail\n", n["pass"], n["fail"] }' "$out"
}
recipe "$@"
