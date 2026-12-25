# zlib 1.3.1, whose configure is its own. Others here need it.
. "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
[ -f "$ORIVON_PREFIX/lib/libz.a" ] && return 0 2> /dev/null || true
fetch zlib https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz 9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
(cd zlib && orivon-configure --static --prefix="$ORIVON_PREFIX" && make -j "$JOBS" libz.a && make install)
