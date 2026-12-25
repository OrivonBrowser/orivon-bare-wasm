# GNU screen 5.0.1.
. "$(dirname "$0")/common.sh"
fetch s/screen/screen_5.0.1.orig.tar.gz 2dae36f4db379ffcd14b691596ba6ec18ac3a9e22bc47ac239789ab58409869d
build () {
  local src
  src=$(cd "$OUT/src" && ls -d screen-5* | grep -v tar | head -1)
  ncurses_flags
  copy_source screen "$OUT/src/$src"
  cd "$dir"
  local cross=(); [ $KIND = linux ] || cross=(--host="$HOST" --build="$BUILD")
  [ -x configure ] || run_step autogen.log ./autogen.sh
  run_step configure.log ./configure --prefix="$dir/install" --disable-pam --disable-utmp --disable-socket-dir ${cross[@]+"${cross[@]}"}
  run_step make.log build_make
}
each build "$@"
