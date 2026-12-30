#!/bin/bash
# build.sh <out>: Rust's standard library for programs of this kit, as the kit carries it: <out>/eh and <out>/fork, each a
# folder rustc takes as --sysroot, with the target's description (target-eh.json, target-fork.json) and the libraries; <out>/libc,
# the source of the libc crate every program gets; first.o and libnow.a, which rust-ld links. It is made from the source the
# pinned compiler came with (std.patch) and that crate (libc.patch), by that compiler, which has to be the one a developer
# gets (../pins-rust): no other release reads these libraries. Runs on Linux; the result is the same for every platform.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$here/../../.." && pwd)
mkdir -p "${1:?build.sh <out>}"; out=$(cd "$1" && pwd)
BW_TOOLS=${BW_TOOLS:-$ROOT/tools}; llvm=$BW_TOOLS/llvm/bin
include=${INCLUDE:-$ROOT/build/sysroots/sysroot-exnref-eh/include}
work=$ROOT/build/rust target=wasm32-orivon-linux-musl
# Inside the standard library's workspace: cargo names a library after the absolute path of a package outside it.
libc=$work/library/libc-patched
version=$(sed -n 's/^linux-x64 rustc .*rustc-\([0-9.]*\)-.*/\1/p' "$here/../pins-rust")
mkdir -p "$work/downloads"
fetch () { # fetch <sha256> <url>
  local file=$work/downloads/${2##*/}
  [ -f "$file" ] && [ "$(sha256sum "$file" | cut -d' ' -f1)" = "$1" ] || curl -fsSL --retry 4 -o "$file" "$2"
  [ "$(sha256sum "$file" | cut -d' ' -f1)" = "$1" ] || { echo "rust: $2 is not the pinned file" >&2; exit 1; }
}
dist=https://static.rust-lang.org/dist
SRC=7fa2b6310c255785f6567c5745b38a7c75070703f777d0c8c53a867019b31128 CARGO=f0a81f7ea2e3238e85fadb3b9f5bc03111ed368697a04dd350567f6ed836d638 LIBC=8cccbe505377e09edd634cc071be482879f2a2c6e8503a71693da34dba924308
fetch $SRC "$dist/rust-src-$version.tar.xz"
fetch $CARGO "$dist/cargo-$version-x86_64-unknown-linux-gnu.tar.xz"
fetch $LIBC https://static.crates.io/crates/libc/libc-0.2.192.crate
stamp=$(cat "$here"/*.patch "$here"/*.json "$0" "$here/../pins-rust" | sha256sum)
if [ "$(cat "$work/.stamp" 2> /dev/null)" != "$stamp" ]; then
  rm -rf "$work/compiler" "$work/library" "$work/target" "$work/.stamp"; mkdir -p "$work/compiler"
  while read -r _ _ hash url; do
    fetch "$hash" "$url"; tar xJf "$work/downloads/${url##*/}" -C "$work/compiler" --strip-components=2 --exclude='*/share' --exclude=manifest.in
  done < <(grep '^linux-x64 ' "$here/../pins-rust")
  tar xJf "$work/downloads/cargo-$version-x86_64-unknown-linux-gnu.tar.xz" -C "$work/compiler" --strip-components=2 --wildcards '*/cargo/bin/cargo'
  tar xJf "$work/downloads/rust-src-$version.tar.xz" -C "$work" --strip-components=6 --wildcards '*/library/*'
  mkdir "$libc"; tar xzf "$work/downloads/libc-0.2.192.crate" -C "$libc" --strip-components=1
  tar xJOf "$work/downloads/rustc-$version-x86_64-unknown-linux-gnu.tar.xz" --wildcards '*/COPYRIGHT-library.html' > "$work/COPYRIGHT-library.html"
  patch -s -p1 -d "$work/library" < "$here/std.patch"; patch -s -p1 -d "$libc" < "$here/libc.patch"
  echo "$stamp" > "$work/.stamp"
fi
for build in eh fork; do
  sysroot=$out/$build/lib/rustlib/$target
  rm -rf "${out:?}/$build"; mkdir -p "$sysroot/lib"
  cp "$here/target-$build.json" "$sysroot/target.json"
  # The compiler is found through a script: the kit's target is a file, which only an option for unstable things takes.
  printf '#!/bin/sh\ncase " $* " in *" --target %s "*) set -- --sysroot="%s" -Zunstable-options "$@" ;; esac\nexec "%s" "$@"\n' $target "$out/$build" "$work/compiler/bin/rustc" > "$work/rustc-$build"
  chmod 755 "$work/rustc-$build"
  features=backtrace,compiler-builtins-mem; [ $build = fork ] || features=panic-unwind,$features
  # No folder of the computer that builds is kept in the libraries.
  flags="-Cembed-bitcode=yes -Zforce-unstable-if-unmarked --cfg=orivon_$build --check-cfg=cfg(orivon_eh,orivon_fork)"
  for map in "$work/library=/rustc/library" "$libc=/libc" "${CARGO_HOME:-$HOME/.cargo}=/cargo" "$work=/build"; do flags+=" --remap-path-prefix=$map"; done
  (cd "$work/library" && env -u RUSTFLAGS -u CARGO_ENCODED_RUSTFLAGS -u CARGO_BUILD_TARGET RUSTC_BOOTSTRAP=1 RUSTC="$work/rustc-$build" CARGO_TARGET_DIR="$work/target/$build" __CARGO_DEFAULT_LIB_METADATA=orivon \
    CARGO_TARGET_WASM32_ORIVON_LINUX_MUSL_RUSTFLAGS="$flags" "$work/compiler/bin/cargo" build --release -p sysroot --target $target --no-default-features --features "$features" \
    -j"${JOBS:-2}" --message-format=json-render-diagnostics) > "$work/$build.json" 2> "$work/$build.log" || { grep -A12 '^error' "$work/$build.log" | head -40; echo "rust: $build NOT BUILT ($work/$build.log)" >&2; exit 1; }
  # What this run made or found fresh, and nothing an earlier one left.
  grep -oE "\"[^\"]*/$target/release/[^\"]*\.rlib\"" "$work/$build.json" | tr -d '"' | grep -v 'libsysroot' | sort -u | while read -r lib; do cp "$lib" "$sysroot/lib/"; done
  [ "$(ls "$sysroot/lib" | wc -l)" -ge 20 ] || { echo "rust: $build has too few libraries" >&2; exit 1; }
  echo "rust: $build built, $(du -sh "$sysroot/lib" | cut -f1)"
done
rm -rf "$out/libc"; mkdir -p "$out/libc"; cp -r "$libc/src" "$libc/LICENSE-MIT" "$libc/LICENSE-APACHE" "$out/libc/"
find "$out/libc" \( -name '*.orig' -o -name '*.rej' \) -delete
"$llvm/clang" --target=wasm32-wasi -matomics -mbulk-memory -O2 -ffreestanding -c "$here/first.c" -o "$out/first.o"
"$llvm/clang" --target=wasm32-wasi -matomics -mbulk-memory -O2 -isystem "$include" -c "$here/now.c" -o "$work/now.o"
rm -f "$out/libnow.a"; "$llvm/llvm-ar" rcsD "$out/libnow.a" "$work/now.o"
# cargo builds a program again when this changes (../libexec/rustc).
{ echo "$stamp"; cat "$include"/__errno_values.h; } | sha256sum | cut -c1-16 > "$out/version"
