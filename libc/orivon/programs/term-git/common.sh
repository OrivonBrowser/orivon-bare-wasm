# Sourced by the recipes of this folder: the helpers of ../term/common.sh, with the two things these programs share.
#   recipe.sh [linux] [wasm]     both by default. PROG_OUT and JOBS as in ../term.
. "$(dirname "${BASH_SOURCE[0]}")/../term/common.sh"
# copy_source <name> <source folder>: a fresh copy to build in, for a program whose build is not out of tree. Sets $dir.
copy_source () {
  dir=$OUT/$1-$KIND
  rm -rf "$dir"; cp -r "$2" "$dir"
}
# The flags that find the ncurses of ncurses.sh.
ncurses_flags () {
  local t=$OUT/ncurses-$KIND/install
  [ -f "$t/lib/libncursesw.a" ] || { echo "run ncurses.sh first" >&2; return 1; }
  export CPPFLAGS="-I$t/include -I$t/include/ncursesw" LDFLAGS="-L$t/lib" PKG_CONFIG_LIBDIR="$t/lib/pkgconfig" PKG_CONFIG=false
}
# run_step <log> <command>...: quiet, and on failure says where to look.
run_step () {
  local log=$1; shift
  "$@" > "$log" 2>&1 || { echo "$(basename "$0" .sh) $KIND: failed ($PWD/$log)"; grep -m8 -E 'error:|undefined symbol|\*\*\*' "$log" | cut -c1-200; return 1; }
}
