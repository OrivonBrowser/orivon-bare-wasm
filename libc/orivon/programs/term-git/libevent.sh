# libevent 2.1.12, which tmux stands on.
. "$(dirname "$0")/common.sh"
fetch libe/libevent/libevent_2.1.12-stable.orig.tar.gz 92e6de1be9ec176428fd2367677e61ceffc2ee1cb119035037a27d346b0403bb
build () {
  configure_make libevent "$OUT/src/libevent-2.1.12-stable" --disable-shared --disable-openssl --disable-samples
  run_step "$OUT/libevent-$KIND/install.log" make -C "$OUT/libevent-$KIND" install
}
each build "$@"
