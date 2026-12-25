# GNU bash 5.3, a shell: it forks, and reads lines with its own readline over ncurses.
export ORIVON_BUILD=fork
. "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
[ -f "$ORIVON_PREFIX/lib/libncursesw.a" ] || bash "$(dirname "${BASH_SOURCE[0]}")/ncurses.sh"
fetch bash $ubuntu/b/bash/bash_5.3.orig.tar.xz a70de6bb41f5e192534a5a1836b1d7fad9a8d4818a6e1506d70f38441552c17a
# memfd_create is what bash takes, and naming shm_open beside it would make a program that shares memory.
(cd bash && orivon-configure ac_cv_func_shm_open=no && make -j "$JOBS")
