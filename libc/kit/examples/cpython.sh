# CPython 3.13 with its modules linked in. A cross build needs the same Python built for this computer first.
export ORIVON_BUILD=fork
. "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
bash "$(dirname "${BASH_SOURCE[0]}")/zlib.sh"
url=https://www.python.org/ftp/python/3.13.18/Python-3.13.18.tar.xz
fetch python $url abb0102e6d4ae027509bcb82327d9dd85515b44a3ba8ad538cfc5e9847029f68
mkdir -p python-here python-wasm
(cd python-here && ../python/configure --without-ensurepip && make -j "$JOBS")
# The test modules that exist only as shared objects, which the build with fork cannot load, are left out.
modules=(); for m in _ctypes_test _testimportmultiple _testmultiphase _testsinglephase _testexternalinspection xxlimited xxlimited_35; do modules+=("py_cv_module_$m=n/a"); done
(cd python-wasm && orivon-configure ../python/configure --with-build-python="$PWD/../python-here/python" --without-ensurepip --prefix=/usr/local \
	"${modules[@]}" CPPFLAGS="-I$ORIVON_PREFIX/include" LDFLAGS="-L$ORIVON_PREFIX/lib" && make -j "$JOBS" && make DESTDIR="$PWD/root" install)
mkdir -p python-wasm/root/tmp
