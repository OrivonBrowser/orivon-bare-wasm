# jq 1.7.1 with its own oniguruma. tools-tests.sh runs its tests.
. "$(dirname "$0")/../term/common.sh"
fetch https://github.com/jqlang/jq/releases/download/jq-1.7.1/jq-1.7.1.tar.gz 478c9ca129fd2e3443fe27314b455e211e0d8c60bc8ff7df703873deeee580c2
src=$OUT/src/jq-1.7.1
build () { configure_make jq "$src" --with-oniguruma=builtin --disable-shared --disable-docs --enable-all-static; }
each build "$@"
