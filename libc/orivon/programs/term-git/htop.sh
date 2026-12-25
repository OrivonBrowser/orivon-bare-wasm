# htop 3.4.1. top is procps-ng's, and htop stands for both here.
. "$(dirname "$0")/common.sh"
fetch https://codeload.github.com/htop-dev/htop/tar.gz/refs/tags/3.4.1 af9ec878f831b7c27d33e775c668ec79d569aa781861c995a0fbadc1bdb666cf
src=$OUT/src/htop-3.4.1
[ -x "$src/configure" ] || (cd "$src" && ./autogen.sh > autogen.log 2>&1)
build () {
  ncurses_flags
  # htop chooses its platform by the triple, and the one for wasi shows nothing. What a program here reads is Linux's /proc.
  if [ $KIND != linux ]; then
    HOST=wasm32-unknown-linux-musl
    # GAPS: the sysroot has no kernel headers yet; this computer's stand in for them.
    local k=$OUT/kernel-headers
    mkdir -p "$k" && cp -r /usr/include/linux /usr/include/asm-generic "$k/" && cp -r /usr/include/x86_64-linux-gnu/asm "$k/"
    export CPPFLAGS="$CPPFLAGS -idirafter $k"
  fi
  configure_make htop "$src" --enable-affinity --enable-unicode --disable-unwind --disable-sensors
}
each build "$@"
