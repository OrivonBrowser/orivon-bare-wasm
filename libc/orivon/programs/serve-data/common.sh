# Sourced by the recipes of this folder. A recipe names a pinned release, builds it with this computer's compiler and with our
# C library (the build with fork), and runs the program's own tests on both. It patches nothing.
#
#   recipe.sh linux|wasm|test-linux|test-host
#
# It stands on ../lang2/common.sh (the sandbox, the cross environment, a library a program needs). Needs scripts/env.sh sourced,
# libc/dev.sh eh fork run and SHIM. PROG_OUT holds sources and builds (build/programs-serve-data); nothing there is committed.
_self=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
PROG_OUT=${PROG_OUT:-$(cd "$_self/../../../.." && pwd)/build/programs-serve-data}
. "$_self/../lang2/common.sh"
DATA=$_self
# The sandbox of test.sh --run starts with a plain PATH: the scripts name the node they were made with.
NODE_DIR=$(dirname "$(command -v node)")
mkdir -p "$OUT/deps" "$OUT/deps-linux" "$OUT/bin"
if [ "$(id -u)" = 0 ]; then chown -R orv "$OUT/deps-linux"; fi

# get <url> <sha256> <file name>: the pinned archive, kept in $OUT/dl under that name.
get () {
  local file=$OUT/dl/$3
  [ -f "$file" ] || { curl -sSfL --connect-timeout 20 --max-time 900 -o "$file.part" "$1" && mv "$file.part" "$file"; }
  echo "$2  $file" | sha256sum -c - > /dev/null || { echo "$3: the archive is not the pinned one" >&2; return 1; }
}
# src <file name> <to>: a fresh tree of the archive, writable by the sandbox's user.
src () {
  rm -rf "$2"; mkdir -p "$2"; tar xf "$OUT/dl/$1" -C "$2" --strip-components=1
  # A distribution's "dfsg" archive leaves the manual out, which configure still wants to write a Makefile for.
  if [ -d "$2" ] && grep -q "doc/Makefile" "$2/configure" 2> /dev/null && [ ! -f "$2/doc/Makefile.in" ]; then mkdir -p "$2/doc"; printf 'all check install clean:\n' > "$2/doc/Makefile.in"; fi
  if [ "$(id -u)" = 0 ]; then chown -R orv "$2"; fi
}
# native <folder> <command line>: in the sandbox, with this computer's compiler and the libraries built beside it.
native () {
  local dir=$1; shift
  sandbox "$dir" sh -c "export PKG_CONFIG_PATH='$OUT/deps-linux/lib/pkgconfig' CPPFLAGS='-I$OUT/deps-linux/include' LDFLAGS='-L$OUT/deps-linux/lib' PATH='$OUT/deps-linux/bin:/usr/local/bin:/usr/bin:/bin'; $*"
}
# lib <name> <file> [configure args]: a library a program needs, installed for both sides.
lib () {
  local name=$1 file=$2 prefix; shift 2
  if [ ! -f "$OUT/deps-linux/.$name" ]; then
    src "$file" "$OUT/build-linux-$name"; prefix=$OUT/deps-linux
    native "$OUT/build-linux-$name" "./configure --prefix='$OUT/deps-linux' --libdir='$OUT/deps-linux/lib' --disable-shared --enable-static ${*//\$PREFIX/$prefix} > configure.log 2>&1 && make -j$JOBS > make.log 2>&1 && make install > install.log 2>&1" ||
      { first_errors "$OUT/build-linux-$name/make.log" "$OUT/build-linux-$name/configure.log"; return 1; }
    touch "$OUT/deps-linux/.$name"
  fi
  if [ ! -f "$OUT/deps/.$name" ]; then
    src "$file" "$OUT/build-wasm-$name"; wasm_env_file; prefix=$OUT/deps
    if [ "$(id -u)" = 0 ]; then chown -R orv "$OUT/deps"; fi
    in_wasm "$OUT/build-wasm-$name" "./configure $CROSS --prefix='$OUT/deps' --libdir='$OUT/deps/lib' --disable-shared --enable-static ${*//\$PREFIX/$prefix} > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1 && make install > install.log 2>&1" ||
      { first_errors "$OUT/build-wasm-$name/make.log" "$OUT/build-wasm-$name/configure.log"; return 1; }
    touch "$OUT/deps/.$name"
  fi
  echo "lib $name: built"
}
# wrap <root> <program>...: each wasm program becomes a script that runs it on the host with <root> as "/", so that a test
# written in shell, Perl, Python or Tcl starts it as it starts a native one. The wasm file stays beside it as <program>.wasm.
wrap () {
  local root=$1 p abs; shift
  for p; do
    abs=$(cd "$(dirname "$p")" 2> /dev/null && pwd)/$(basename "$p")
    # A program wrapped before has its script written anew.
    if [ "$(head -c 4 "$abs" 2> /dev/null | od -An -tx1 | tr -d ' ')" = 0061736d ]; then mv "$abs" "$abs.wasm"; elif [ ! -f "$abs.wasm" ]; then continue; fi
    cat > "$abs" <<END
#!/bin/sh
# Inside the guest the script runs the program beside it, which is how one program of a suite starts another.
[ -z "\${ORIVON_GUEST:-}" ] || exec "\$0.wasm" "\$@"
export ORIVON_GUEST=1
PATH=$NODE_DIR:\$PATH HOSTRUN_ROOT=\${HOSTRUN_ROOT:-$root} SHIM=$SHIM HOSTRUN_ARGV0="\$0" exec $DATA/../lang2/hostrun "$abs.wasm" "\$@"
END
    chmod +x "$abs"
  done
}
# wasm_programs <folder>: the wasm programs under it.
wasm_programs () {
  find "$1" -type f -perm -u+x ! -name '*.wasm' | while IFS= read -r f; do
    [ "$(head -c 4 "$f" | od -An -tx1 | tr -d ' ')" != 0061736d ] || echo "$f"
  done
}
# each <results> <command...>: runs "<command> <name>" for each name on stdin and writes "PASS name" or "FAIL name status",
# TESTS_AT_ONCE at a time; each output is kept in <results>.d/. With RESUME set, results are added to what is there.
each () {
  local out=$1; shift
  [ -n "${RESUME:-}" ] || : > "$out"; mkdir -p "$out.d"
  if [ "$(id -u)" = 0 ]; then chown orv "$out" "$out.d"; fi
  xargs -P "${TESTS_AT_ONCE:-$JOBS}" -I{} bash -c 'name=$1; shift; "$@" "$name" > "$0/$(printf %s "$name" | tr -c "A-Za-z0-9_." _)" 2>&1 < /dev/null; s=$?; [ $s = 0 ] && echo "PASS $name" || echo "FAIL $name $s"' "$out.d" {} "$@" >> "$out"
}
export SHIM
# ../lang2/common.sh copies a source as the caller; the sandbox of a root caller is another user, which must write in it.
tree () { fetch "$2" "$3"; rm -rf "$4"; cp -a "$OUT/src/$1" "$4"; if [ "$(id -u)" = 0 ]; then chown -R orv "$4" "$OUT/deps"; fi; }
