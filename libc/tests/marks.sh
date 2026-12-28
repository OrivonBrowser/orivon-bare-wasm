#!/bin/bash
# marks.sh <sysroot> <eh|fork|pic|forkpic>: only a program that shares memory is one the host starts with the arena, which costs it its start
# and every memory access. Small programs are linked against the sysroot. Linked statically, such a program exports __orivon_shared, or in the
# build with fork __orivon_shared_later: that one takes the arena at its first shared mapping, or before its first thread.
# Linked to load libraries it holds the whole library and always exports it, so there the host reads its code for a direct call of
# shmat, shm_open or sem_open. Both build scripts run it.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); sysroot=$1 kind=$2
command -v wasixcc > /dev/null || { BW_SYSROOTS=$(dirname "$sysroot"); . "$ROOT/scripts/env.sh"; }
case $kind in
  fork) flags="WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no" ;;
  eh) flags="WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no" ;;
  pic) flags="WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes" ;;
  forkpic) flags="WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=yes" ;;
  *) echo "marks: unknown kind $kind" >&2; exit 64 ;;
esac
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; bad=0

# marked <program.wasm>: whether the host would give it the arena.
marked () {
  if [ "$kind" = pic ] || [ "$kind" = forkpic ]; then
    wasm-dis --all-features "$1" 2> /dev/null | grep -qE '\((return_)?call \$(shmat|shm_open|sem_open|__orivon_shm_open|__orivon_sem_open)([ )]|$)'
  elif [ "$kind" = fork ]; then
    node -e 'const m = new WebAssembly.Module(require("fs").readFileSync(process.argv[1])); const has = (n) => WebAssembly.Module.exports(m).some((e) => e.name === n); process.exit(has("__orivon_shared_later") && !has("__orivon_shared") ? 0 : 1)' "$1"
  else
    node -e 'const m = new WebAssembly.Module(require("fs").readFileSync(process.argv[1])); process.exit(WebAssembly.Module.exports(m).some((e) => e.name === "__orivon_shared") ? 0 : 1)' "$1"
  fi
}
# timed <program.wasm>: whether the host would rewrite its loops to take signals, for a timer it can arm.
timed () {
  if [ "$kind" = pic ] || [ "$kind" = forkpic ]; then
    # The library's own alarm calls setitimer, so only the calls of other functions count.
    wasm-dis --all-features "$1" 2> /dev/null | awk '
      /^ \(func \$/ { own = ($2 ~ /^\$(setitimer|alarm|ualarm|timer_create)$/) }
      !own && /\((return_)?call \$(setitimer|alarm|ualarm|timer_create)([ )]|$)/ { found = 1 }
      END { exit !found }'
  else
    node -e 'const m = new WebAssembly.Module(require("fs").readFileSync(process.argv[1])); process.exit(WebAssembly.Module.exports(m).some((e) => e.name === "__orivon_timers") ? 0 : 1)' "$1"
  fi
}
# check <name> <yes|no: marked> <source> [timed: ask about the timers, not about shared memory]
check () {
  printf '%s\n' "$3" > "$work/$1.c"
  # shellcheck disable=SC2086
  env $flags WASIXCC_SYSROOT="$sysroot" WASIXCC_RUN_WASM_OPT=no wasixcc -D_GNU_SOURCE -O1 -g -w "$work/$1.c" -o "$work/$1.wasm" > "$work/$1.log" 2>&1 ||
    { echo "marks: $1 does not build"; head -5 "$work/$1.log"; bad=1; return; }
  local got=no ask=${4:-marked}; "$ask" "$work/$1.wasm" && got=yes
  [ $got = "$2" ] || { echo "marks: $1 ($kind): $ask is $got, not $2"; bad=1; }
}
check nothing no 'int main(void) { return 0; }'
check raw no '#include <sys/syscall.h>
#include <unistd.h>
int main(void) { char b[4]; return syscall(SYS_getrandom, b, 4, 0) != 4; }'
check advice no '#include <sys/mman.h>
int main(void) { return madvise(0, 0, MADV_NORMAL); }'
[ "$kind" != fork ] || check fork no '#include <unistd.h>
int main(void) { return fork() < 0; }'
check sockets no '#include <netdb.h>
#include <sys/socket.h>
#include <stdio.h>
int main(void) { struct addrinfo *a; printf("%d\n", socket(AF_INET, SOCK_STREAM, 0)); return getaddrinfo("localhost", 0, 0, &a); }'
check threads no '#include <pthread.h>
#include <semaphore.h>
static void *run(void *a) { return a; }
int main(void) { pthread_t t; sem_t s; sem_init(&s, 0, 1); return pthread_create(&t, 0, run, 0) || pthread_join(t, 0); }'
check named yes '#include <fcntl.h>
#include <sys/mman.h>
int main(void) { return shm_open("/marks", O_CREAT | O_RDWR, 0600) < 0; }'
check attached yes '#include <sys/shm.h>
int main(void) { return shmat(shmget(IPC_PRIVATE, 1, 0600), 0, 0) == (void *)-1; }'
check quiet no 'int main(void) { return 0; }' timed
check stdio no '#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(void) { char *p = malloc(8); printf("%p\n", (void *)p); sleep(1); return system("true"); }' timed
check alarm yes '#include <unistd.h>
int main(void) { alarm(1); return 0; }' timed
check ualarm yes '#include <unistd.h>
int main(void) { ualarm(1, 0); return 0; }' timed
check itimer yes '#include <sys/time.h>
int main(void) { struct itimerval v = {0}; return setitimer(ITIMER_REAL, &v, 0); }' timed
check posix yes '#include <signal.h>
#include <time.h>
int main(void) { timer_t t; return timer_create(CLOCK_MONOTONIC, 0, &t); }' timed
exit $bad
