# OpenSSL 3.5.2 and curl 8.15.0 over it, with zlib.
export ORIVON_BUILD=fork
. "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
bash "$(dirname "${BASH_SOURCE[0]}")/zlib.sh"
fetch openssl https://github.com/openssl/openssl/releases/download/openssl-3.5.2/openssl-3.5.2.tar.gz c53a47e5e441c930c3928cf7bf6fb00e5d129b630e0aa873b08258656e7345ec
# OpenSSL has no name for this target: linux-generic32 is what a 32-bit Linux takes.
(cd openssl && orivon-configure ./Configure linux-generic32 no-shared no-module no-docs no-asm no-tests --prefix="$ORIVON_PREFIX" --libdir=lib &&
	make -j "$JOBS" build_sw && make install_sw)
fetch curl https://github.com/curl/curl/releases/download/curl-8_15_0/curl-8.15.0.tar.gz d85cfc79dc505ff800cb1d321a320183035011fa08cb301356425d86be8fc53c
(cd curl && orivon-configure --with-openssl="$ORIVON_PREFIX" --with-zlib="$ORIVON_PREFIX" --without-libpsl --without-brotli --without-zstd \
	--without-nghttp2 --without-libidn2 --disable-ldap --disable-docs && make -j "$JOBS")
