#!/bin/bash
# libxml2 2.13 and its own tests. libxml2.sh linux|wasm|test-linux|test-host [meson test names]
. "$(dirname "$0")/common.sh"
V=2.13.5 URL=https://codeload.github.com/GNOME/libxml2/tar.gz/refs/tags/v2.13.5 SUM=87d681718760ba42e749a61482d71b34d1d566843e9ade39a73fea92caf8293b
OPTS="-Ddefault_library=static -Dpython=false -Dreadline=false -Dhistory=false -Dlzma=disabled -Dicu=disabled -Dhttp=true"

linux () { fetch $URL $SUM; meson_linux libxml2 libxml2-$V $OPTS; }
wasm () { wasm_env_file; zlib; fetch $URL $SUM; meson_wasm libxml2 libxml2-$V $OPTS; }
test_linux () { meson_test linux libxml2 "$@"; }
test_host () { meson_test wasm libxml2 "$@"; }
steps "$@"
