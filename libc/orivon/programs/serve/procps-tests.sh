#!/bin/bash
# procps-tests.sh: what procps-ng's programs say about processes the script starts itself, on this computer's Linux in the
# sandbox of libc/test.sh and then on the host. After procps.sh fetch linux host and programs/term/bash.sh, coreutils.sh,
# sed.sh and grep.sh. procps' own testsuite needs DejaGnu, which there is none of on the host.
# Each line is a fact that does not change from run to run. Prints "DIFF" lines where the two differ, and a count.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../../.." && pwd)
: "${SHIM:?SHIM names a checkout of orivon-shim}"
CACHE=${PROGRAMS_CACHE:-$ROOT/build/programs}
work=$CACHE/procps-tests
rm -rf "$work"; mkdir -p "$work/linux" "$work/host/bin" "$work/host/tmp" "$work/host/etc" "$work/host/root"
for p in ps/pscommand pgrep pkill pidof pwdx kill free uptime vmstat pmap slabtop sysctl tload watch pidwait top/top; do
  n=${p##*/}; [ $n = pscommand ] && n=ps
  cp "$CACHE/procps/linux/src/$p" "$work/linux/$n" && cp "$CACHE/procps/host/src/$p" "$work/host/bin/$n" || exit 1
done
cp "$CACHE"/bin-wasm/{sleep,grep,sed,cat,awk,wc,tr,head,sort,env,rm,mkdir} "$work/host/bin/" 2> /dev/null
cp "$CACHE/bash-wasm/bash" "$work/host/bin/bash"; cp "$CACHE/bash-wasm/bash" "$work/host/bin/sh"
cat > "$work/facts.sh" <<'EOT'
say () { echo "$1: $2"; }
cp "$(command -v sleep)" /tmp/procps-marked 2> /dev/null || cp sleep /tmp/procps-marked
/tmp/procps-marked 30 & a=$!; /tmp/procps-marked 31 & b=$!; sleep 1
say "pgrep by name" "$(pgrep procps-marked | wc -l)"
say "pgrep -f an argument" "$([ "$(pgrep -f 'marked 31')" = $b ] && echo the one)"
say "pgrep -c" "$(pgrep -c procps-marked)"
say "pgrep -l names it" "$(pgrep -l procps-marked | head -1 | awk '{print $2}')"
say "pgrep -x nothing" "$(pgrep -x nothing-such; echo $?)"
say "pidof" "$(pidof procps-marked | wc -w)"
say "ps -p comm" "$(ps -o comm= -p $a)"
say "ps -p args" "$(ps -o args= -p $b)"
say "ps -p ppid is the shell" "$([ "$(ps -o ppid= -p $a | tr -d ' ')" = $$ ] && echo yes)"
say "ps state" "$(ps -o stat= -p $a | head -c 1)"
say "ps -e lists it" "$(ps -e | grep -c procps-marked)"
say "ps aux lists it" "$(ps aux | grep -c '[p]rocps-marked 3')"
say "ps -ef lists it" "$(ps -ef | grep -c '[p]rocps-marked 3')"
say "ps f tree" "$(ps axf -o args | grep -c '[p]rocps-marked 3')"
cd /tmp; /tmp/procps-marked 2 & c=$!; cd - > /dev/null; say "pwdx" "$(pwdx $c | sed 's,.*/,,')"; wait $c
kill -STOP $a; sleep 1; say "ps after STOP" "$(ps -o stat= -p $a | head -c 1)"; kill -CONT $a; sleep 1; say "ps after CONT" "$(ps -o stat= -p $a | head -c 1)"
say "pmap first line" "$(pmap $a | head -1 | sed 's/^[0-9]*: *//')"
say "pmap total" "$(pmap $a | grep -c total)"
say "top -b -n1 lists it" "$(top -b -n1 | grep -c procps-mark)"
say "top -b -p" "$(top -b -n1 -p $a | grep -c procps-mark)"
say "free has Mem and Swap" "$(free | grep -c -E '^(Mem|Swap):')"
say "free -h units" "$(free -h | grep -c 'i ')"
say "uptime" "$(uptime | grep -c 'load average')"
say "uptime -p" "$(uptime -p | head -c 3)"
say "vmstat header" "$(vmstat | head -1 | head -c 5)"
say "vmstat -s lines" "$(vmstat -s | grep -c memory)"
say "slabtop status" "$(slabtop -o > /dev/null 2>&1; echo $?)"
say "sysctl ostype" "$(sysctl -n kernel.ostype)"
say "sysctl pid_max is a number" "$(sysctl -n kernel.pid_max | grep -c '^[0-9]*$')"
say "watch runs" "$(COLUMNS=80 LINES=24 TERM=xterm timeout -s INT 3 watch -n 1 echo watched 2>/dev/null | grep -c watched | sed 's/[1-9][0-9]*/yes/')"
say "kill -l 15" "$(kill -l 15)"
say "kill -0" "$(kill -0 $a; echo $?)"
pkill -f 'marked 31'; wait $b; say "pkill -f ends it" "$?"
kill $a; wait $a; say "kill ends it" "$?"
/tmp/procps-marked 1 & c=$!; pidwait procps-marked; say "pidwait" "$?"; wait $c; say "it had ended" "$?"
rm /tmp/procps-marked
EOT
cp "$work/facts.sh" "$work/host/facts.sh"; [ "$(id -u)" != 0 ] || chown -R orv "$work"
TEST_ENV="PATH=$work/linux:/usr/bin:/bin" timeout -k 5 120 bash "$ROOT/libc/test.sh" --run "$work/linux" bash "$work/facts.sh" < /dev/null > "$work/linux.log" 2>&1
timeout -k 5 300 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/host" --env PATH=/bin --env HOME=/root --env TMPDIR=/tmp \
  --env USER="$(id -un)" --argv0 bash "$work/host/bin/bash" /facts.sh < /dev/null > "$work/host.log" 2>&1
diff "$work/linux.log" "$work/host.log" | grep '^[<>]' | sed 's/^/DIFF /'
echo "RESULT procps: $(grep -c -x -F -f "$work/linux.log" "$work/host.log") of $(wc -l < "$work/linux.log") facts its programs print on Linux are printed on the host"
