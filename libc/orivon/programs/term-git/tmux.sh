# tmux 3.5a, after libevent.sh and ncurses.sh.
. "$(dirname "$0")/common.sh"
fetch t/tmux/tmux_3.5a.orig.tar.gz 16216bd0877170dfcc64157085ba9013610b12b082548c7c9542cc0103198951
build () {
  # Its config.sub is from 2017 and knows no wasi: tell it what a program here sees, a Linux with musl.
  [ $KIND = linux ] || HOST=wasm32-unknown-linux-musl
  local e=$OUT/libevent-$KIND/install
  ncurses_flags
  export CPPFLAGS="$CPPFLAGS -I$e/include" LDFLAGS="$LDFLAGS -L$e/lib" PKG_CONFIG_LIBDIR="$PKG_CONFIG_LIBDIR:$e/lib/pkgconfig"
  unset PKG_CONFIG
  configure_make tmux "$OUT/src/tmux-3.5a"
}
each build "$@"
