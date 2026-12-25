# bc 1.07.1. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/../term/common.sh"
fetch b/bc/bc_1.07.1.orig.tar.gz 62adfca89b0a1c0164c2cdca59ca210c1d44c3ffc46daf9931cf4942664cb02a
src=$OUT/src/bc-1.07.1
# bc's build writes libmath.h by running the bc it has just built, so a cross build takes the one the build for this
# computer wrote (recipe.sh linux first).
build () {
  if [ $KIND = wasm ]; then
    local dir=$OUT/bc-wasm lib=$OUT/bc-linux/bc/libmath.h
    rm -rf "$dir"; mkdir -p "$dir"
    (cd "$dir" && "$src/configure" --host="$HOST" --build="$BUILD" --prefix="$dir/install" > configure.log 2>&1 &&
      cp "$lib" bc/libmath.h && build_make MAKE='make -o libmath.h' > make.log 2>&1) || { echo "wasm bc: not built ($dir)"; exit 1; }
  else configure_make bc "$src"; fi
}
each build "$@"
