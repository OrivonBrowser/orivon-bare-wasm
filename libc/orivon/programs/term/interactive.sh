# An interactive bash, typed at on a pseudo terminal through script(1): line editing, history, completion and jobs,
# on this computer's Linux in the sandbox of test.sh and on the host.
#   interactive.sh [part of a case's name]    after bash.sh and coreutils.sh
# A case is a name, the line its output must hold, and what to type: keys as printf takes them, ~N a pause of N seconds.
. "$(dirname "$0")/common.sh"
set +e
: "${SHIM:?SHIM names a checkout of orivon-shim}"
work=$OUT/interactive
rm -rf "$work"; mkdir -p "$work/linux" "$work/root/bin" "$work/root/tmp" "$work/root/etc"
cp "$OUT/bash-wasm/bash" "$work/root/bin/bash"
cp "$OUT/bin-wasm/sleep" "$OUT/bin-wasm/cat" "$OUT/bin-wasm/wc" "$OUT/bin-wasm/tr" "$work/root/bin/"
only=${1:-} good_linux=0 good_host=0 total=0
# The shell may be gone before the last keys are typed at it.
trap '' PIPE

# Waits until the file holds the text, for at most ten seconds; PATIENCE (tenths of a second) and CASE_SECONDS give a slow or loaded computer longer.
await () { local i; for ((i = 0; i < ${PATIENCE:-100}; i++)); do grep -aqF -- "$2" "$1" 2> /dev/null && return 0; sleep 0.1; done; return 1; }
# Types a case at a shell already started (pid $1, its terminal's log $2, its input on descriptor 9) and ends it: the
# shell is told to leave, and whatever is still there ten seconds later is stopped.
converse () {
  local pid=$1 log=$2 k i; shift 2
  if await "$log" '$ '; then
    for k; do case $k in "~"*) sleep "${k#\~}" ;; *) printf '%b' "$k" >&9; sleep 0.4 ;; esac; done
    sleep 1; printf 'exit\r' >&9; sleep 0.5; printf 'exit\r' >&9
  fi
  for ((i = 0; i < 100; i++)); do kill -0 "$pid" 2> /dev/null || break; sleep 0.1; done
  exec 9>&-
  kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
}
# The lines the terminal showed, without the control sequences around them.
lines () { sed 's/\x1b\[[0-9;?]*[A-Za-z]//g; s/\r*$//; s/.*\r//' "$1"; }
prepare () { rm -rf "$1/work"; mkdir -p "$1/work"; : > "$1/work/uniquefile_abc"; : > "$1/work/pre_one"; : > "$1/work/pre_two"; echo 'set enable-bracketed-paste off' > "$1/work/rc"; }
vars="HOME=. INPUTRC=rc TERM=xterm PS1='\$ ' PS2='> ' HISTFILE=history"

check () {
  local name=$1 want=$2; shift 2
  [[ $name == *"$only"* ]] || return 0
  total=$((total + 1))
  local result="$name:"
  prepare "$work/linux"
  rm -f "$work/linux/in"; mkfifo "$work/linux/in"; : > "$work/linux/log"; chmod a+rw "$work/linux/in" "$work/linux/log"
  TEST_STDIN=$work/linux/in timeout -k 5 ${CASE_SECONDS:-45} bash "$ROOT/libc/test.sh" --run "$work/linux/work" \
    script -qfec "stty cols 80 rows 24; env $vars $OUT/bash-linux/bash --norc --noprofile -i" "$work/linux/log" > /dev/null 2>&1 &
  local pid=$!
  exec 9<> "$work/linux/in"
  converse "$pid" "$work/linux/log" "$@"
  if lines "$work/linux/log" | grep -Fxq -- "$want"; then good_linux=$((good_linux + 1)); result+=" linux ok"; else result+=" linux NOT"; cp "$work/linux/log" "$work/linux/$total.log"; fi
  prepare "$work/root"
  rm -f "$work/host-in"; mkfifo "$work/host-in"; : > "$work/host-log"
  timeout -k 5 ${CASE_SECONDS:-45} script -qfec "stty cols 80 rows 24; node --experimental-wasm-exnref '$SHIM/scripts/wasix-run.mjs' --tty --dir '$work/root' \
    --env HOME=. --env INPUTRC=rc --env TERM=xterm --env 'PS1=\$ ' --env 'PS2=> ' --env HISTFILE=history --env PATH=/bin --cwd /work '$work/root/bin/bash' --norc --noprofile -i" \
    "$work/host-log" < "$work/host-in" > "$work/host-script.out" 2>&1 &
  pid=$!
  exec 9> "$work/host-in"
  converse "$pid" "$work/host-log" "$@"
  if lines "$work/host-log" | grep -Fxq -- "$want"; then good_host=$((good_host + 1)); result+=", host ok"; else result+=", host NOT"; cp "$work/host-log" "$work/host-$total.log"; fi
  echo "$result"
}

check 'move and insert' foo 'ech foo\001\006\006\006o\r'
check 'arrows and backspace' aXbd 'echo ab\033[DX\033[Cc\177d\r'
check 'kill word and yank twice' 'aa bb bb' 'echo aa bb\027\031 \031\r'
check 'move by word, kill to the end' keep 'echo keep drop\033b\013\177\r'
check 'discard the line and undo' xyz 'echo xyz\025\037\r'
check 'transpose characters' ab 'echo ba\024\r'
check 'upper-case a word' WORD 'echo word\033b\033u\r'
check 'numeric argument' zzzzz 'echo \0335z\r'
check 'previous line' h12 'echo h1\r' '\033[A' '2\r'
check 'search back through history' found-needle 'echo found-needle\r' 'echo other\r' '\022needle' '\r'
check 'history expansion' bang-bang 'echo bang\r' 'echo !!:1-!!:1\r'
check 'last argument of the line before' last 'echo first last\r' 'echo \033.\r'
check 'history written and read back' '    1  echo kept' 'echo kept\r' 'history -w h; history -c; history -r h; history 9 | while read -r a b; do [[ $b == "echo kept" ]] && printf "    1  %s\\\\n" "$b"; done\r'
check 'complete a file name' uniquefile_abc 'echo uniq\t\r'
check 'complete a function name' FUN 'zzfunc() { echo FUN; }\r' 'zzf\t\r'
check 'list completions' 'pre_one  pre_two' 'echo pre_\t\t' '\003'
check 'complete a variable name' val 'LONGNAME_X=val\r' 'echo $LONGN\t\r'
check 'programmable completion' alpha '_c() { COMPREPLY=(alpha); }; complete -F _c echo\r' 'echo al\t\r'
check 'vi editing mode' hi 'set -o vi\r' 'ech hi' '\033' '~1' '0eao' '\033' '~1' '\r'
check 'a command over several lines' L2 'for i in 1 2; do\r' 'echo L$i\r' 'done\r'
check 'interrupt a program' status-130 'sleep 30\r' '~1' '\003' '~1' 'echo status-$?\r'
check 'interrupt the line' here 'echo gone\003' '~1' 'echo here\r'
check 'stop, continue in the background, kill' end1 'sleep 30\r' '~1' '\032' '~1' 'jobs\r' 'bg\r' '~1' 'kill %1; wait; echo end$((1))\r' '~1'
check 'stop and bring to the front' through 'cat\r' '~1' '\032' '~1' 'fg\r' '~1' 'through\r' '~1' '\004'
check 'a job done in the background' after-job 'sleep 1 &\r' '~3' '\r' 'jobs; echo after-job\r'
check 'a pipeline stopped whole and brought back' piped 'cat | cat | cat\r' '~2' '\032' '~2' 'jobs\r' 'fg\r' '~2' 'piped\r' '~2' '\004'
check 'a pipeline stopped names every process' 3 'sleep 30 | sleep 30 | sleep 30\r' '~2' '\032' '~1' 'jobs -p %1 | wc -l; jobs -l | wc -l\r' '~1' 'kill -9 %1\r' '~1'
check 'a stopped job ends by kill' gone7 'sleep 30\r' '~2' '\032' '~1' 'kill %1; wait %1; echo gone7\r' '~3'
check 'quit a program' status-131 'sleep 30\r' '~2' '\034' '~2' 'echo status-$?\r'
check 'here-document' TWO 'tr a-z A-Z <<E\r' 'two\r' 'E\r' '~1'
check 'here-string through a pipe' 4 'wc -c <<<abc | tr -d " "\r' '~1'
check 'trap on interrupt' trapped 'trap "echo trap\"\"ped" INT\r' 'sleep 30\r' '~2' '\003' '~2' 'echo\r'
check 'trap on exit of a subshell' bye '(trap "echo bye" EXIT)\r' '~1'
check 'process substitution' 2 'cat <(echo a) <(echo b) | wc -l | tr -d " "\r' '~2'
check 'process substitution written to' OUT 'echo out | tee >(tr a-z A-Z) >/dev/null\r' '~3'
check 'ulimit of open files' 64 'ulimit -n 64; ulimit -n\r' '~1'
check 'ulimit stops a descriptor' refused 'ulimit -n 12; exec 20>/dev/null || echo refused\r' '~1'
check 'a prompt with colours' colour-ok "PS1='\\[\\e[1;32m\\]green\\[\\e[0m\\]$ '\r" 'echo colour-ok\r' '~1'
check 'editing under a coloured prompt' abXc "PS1='\\[\\e[31m\\]red\\[\\e[0m\\]> '\r" 'echo abc\033[DX\r' '~1'
check 'the size of the window' '24 80' 'stty size\r' '~1'
check 'the size kept in the shell' 80x24 'shopt -s checkwinsize; (:); echo ${COLUMNS}x$LINES\r' '~1'
check 'a line longer than the window' 200 'x='"$(printf 'y%.0s' {1..200})"'; echo ${#x}\r' '~2'
check 'many lines pasted at once' 1275 'n=0\r'"$(for i in {1..50}; do printf '((n+=%d))\\r' $i; done)"'echo $n\r' '~5'
check 'bracketed paste is one line' 'pasted 1' 'bind "set enable-bracketed-paste on"\r' '\033[200~echo pasted 1\033[201~' '~1' '\r' '~1'
echo "RESULT interactive bash: $good_linux of $total on Linux, $good_host of $total on the host"
