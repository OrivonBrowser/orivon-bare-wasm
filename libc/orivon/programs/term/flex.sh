# flex 2.6.4. It writes its scanners through m4, which it starts at the path configure was given. flex-tests.sh runs what
# was built.
. "$(dirname "$0")/common.sh"
fetch f/flex/flex_2.6.4.orig.tar.gz e87aae032bf07c26f85ac0ed3250998c37621d95f8bd748b31f15b33c45ee995
src=$OUT/src/flex-2.6.4
build () {
  # Its config.sub is older than WebAssembly: it is told it builds for another processor than this one.
  [ $KIND = linux ] || { export M4=/usr/bin/m4 HOST=arm-linux-musl ac_cv_func_malloc_0_nonnull=yes ac_cv_func_realloc_0_nonnull=yes; }
  # stage1flex runs on this computer; without _GNU_SOURCE it takes reallocarray for an int and faults, as on any cross build.
  export CFLAGS_FOR_BUILD=-D_GNU_SOURCE
  configure_make flex "$src" --disable-nls --disable-shared
}
each build "$@"
