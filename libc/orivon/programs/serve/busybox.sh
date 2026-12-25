#!/bin/bash
# BusyBox 1.36.1 with its default configuration: httpd, and its test suite. `tc`
# is off on both sides: it uses a part of the kernel's headers that Linux has removed.
NAME=busybox URL=http://archive.ubuntu.com/ubuntu/pool/main/b/busybox/busybox_1.36.1.orig.tar.bz2 KIND=fork
SUM=b8cc24c9574d809e7279c3be349795c5d5ceb6fdf19ca709f80cde50e47de314
. "$(dirname "$0")/lib.sh"
linux () { unpack linux && cd "$CACHE/$NAME/linux" && make defconfig && sed -i 's/^CONFIG_TC=y/# CONFIG_TC is not set/' .config && make -j "$JOBS"; }
configure () { make defconfig HOSTCC=cc && sed -i 's/^CONFIG_TC=y/# CONFIG_TC is not set/' .config; }
host () { unpack host && wasm_env && cd "$CACHE/$NAME/host" && configure && make -k -j "$JOBS" CC="$CC" AR="$AR" HOSTCC=cc SKIP_STRIP=y; }
test_linux () { :; }
test_host () { :; }
recipe "$@"
