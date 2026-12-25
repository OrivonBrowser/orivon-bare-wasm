#!/bin/bash
# GLib 2.82 and its own tests (glib, gobject, gthread and gio's). glib.sh linux|wasm|test-linux|test-host [meson test names]
. "$(dirname "$0")/common.sh"
V=2.82.5 URL=https://codeload.github.com/GNOME/glib/tar.gz/refs/tags/2.82.5 SUM=88a95bf56d1e0dec9480081995ebe238e0e51cc6fff687c8724f36fe04d6627f
OPTS="-Dtests=true -Ddefault_library=static -Dnls=disabled -Dselinux=disabled -Dlibmount=disabled -Dman-pages=disabled -Ddocumentation=false -Dintrospection=disabled -Dglib_debug=disabled -Dxattr=false"

pcre () { dep pcre2 pcre2-10.45 https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.45/pcre2-10.45.tar.bz2 21547f3516120c75597e5b30a992e27a592a31950b5140e7b8bfde3f192033c4; }
# The archive leaves out gvdb, which GLib takes in as a subproject, at the revision its wrap file names.
source_tree () {
  fetch $URL $SUM; [ -f "$OUT/src/glib-$V/subprojects/gvdb/meson.build" ] && return 0
  local at=0854af0fdb6d527a8d1999835ac2c5059976c210
  fetch https://codeload.github.com/GNOME/gvdb/tar.gz/$at 08352e54e8216d9001820c627c62858585465b51dc557cc22f0f4770ed182ebd
  cp -a "$OUT/src/gvdb-$at/." "$OUT/src/glib-$V/subprojects/gvdb"
}
linux () { source_tree; meson_linux glib glib-$V $OPTS; }
wasm () { wasm_env_file; zlib; pcre; source_tree; meson_wasm glib glib-$V $OPTS; }
test_linux () { meson_test linux glib "$@"; }
# GLib calls its callbacks through pointers of other types (a destroy function taking one argument called with two), so its
# programs are started with casts allowed.
# gio's D-Bus tests start a dbus-daemon from the PATH: the one dbus.sh built is put there, as a Linux system has one.
test_host () {
  local daemon=$OUT/dbus-wasm/bus/dbus-daemon
  [ ! -f "$daemon" ] || { mkdir -p "$OUT/glib-wasm/usr/bin" && cp "$daemon" "$OUT/glib-wasm/usr/bin/"; own "$OUT/glib-wasm/usr"; }
  meson_test wasm glib "$@"
}
steps "$@"
