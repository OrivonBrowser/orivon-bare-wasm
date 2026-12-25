# SQLite 3.50.4 and its shell.
export ORIVON_BUILD=fork
. "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
fetch sqlite https://codeload.github.com/sqlite/sqlite/tar.gz/refs/tags/version-3.50.4 74ed9d2e5930d79564d92b838a61f943a9df01403b51f479fb64ce9aa5dca70d
# SQLite takes a path of its own under __wasi__, which leaves out its write-ahead log and more of what this library has. The
# name is taken back after the system's headers, which need it, have been read.
printf '#define _GNU_SOURCE\n#include <wasi/api.h>\n#include <fcntl.h>\n#include <unistd.h>\n#include <sys/stat.h>\n#include <sys/mman.h>\n#undef __wasi__\n' > sqlite/as-linux.h
(cd sqlite && orivon-configure --disable-tcl CFLAGS="-O2 -include $PWD/as-linux.h" && make -j "$JOBS" sqlite3)
