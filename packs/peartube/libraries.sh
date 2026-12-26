#!/bin/bash
# libraries.sh [<src folder> <build folder>] (default: BW_SRC and BW_BUILD, as scripts/build.sh gives them): builds the Rust library of each add-on of addons.json as a static archive for WASIX, where the
# add-on's CMakeLists.txt (patched) looks: <build folder>/cargo/wasm32-wasmer-wasi-dl/release/, headers in <build folder>/cargo/include.
# <src folder> holds the add-ons' sources as scripts/fetch.mjs lays them. Run it after `. scripts/env.sh`: C and C++ in a crate go through
# the same compilers and the same C library as the program.
set -euo pipefail
PACK=$(cd "$(dirname "$0")" && pwd); ROOT=${BW_ROOT:-$(cd "$PACK/../.." && pwd)}
SRC=$(cd "${1:-$BW_SRC}" && pwd); mkdir -p "${2:-$BW_BUILD}"; BUILD=$(cd "${2:-$BW_BUILD}" && pwd)
export RUST_WASIX=${RUST_WASIX:-${BW_TOOLS:-$ROOT/tools}/rust-wasix}
bash "$PACK/toolchain.sh"
WORK=$BUILD/cargo; TARGET=wasm32-wasmer-wasi-dl; mkdir -p "$WORK/include" "$WORK/sources"
dep() { node -p "require('$PACK/deps.json')$1"; }
get() { curl -sSfL --retry 4 --retry-delay 2 -m 600 "$1"; }

# A source that is not an add-on: a commit of a repository, or a crate, with patches/<name>/ applied.
mkdir -p "$PACK/dist"
source_of() { # <name>
  local name=$1 to=$WORK/sources/$1
  # Made again when its pin or one of its patches changes.
  local pin; pin=$( { dep "['crates']['$name'] ?? require('$PACK/deps.json').libraries['$name']"; cat "$PACK/patches/$name"/*.patch 2>/dev/null || true; } | sha256sum | cut -c1-64)
  [ "$(cat "$to/.ready" 2>/dev/null)" = "$pin" ] && return 0
  rm -rf "$to"; mkdir -p "$to"
  if [ "$(dep "['crates']['$name']?.url !== undefined")" = true ]; then
    get "$(dep ".crates['$name'].url")" > "$to.crate"
    echo "$(dep ".crates['$name'].sha256")  $to.crate" | sha256sum -c --quiet
    tar xzf "$to.crate" -C "$to" --strip-components=1; rm "$to.crate"
  else
    local at=libraries; [ "$(dep ".crates['$name'] !== undefined")" = true ] && at=crates
    get "https://codeload.github.com/$(dep ".$at['$name'].repo")/tar.gz/$(dep ".$at['$name'].commit")" | tar xz -C "$to" --strip-components=1
  fi
  # Not `git apply`: in a folder that a checkout around it ignores, it applies nothing and says nothing.
  local patch; for patch in "$PACK/patches/$name"/*.patch; do [ ! -e "$patch" ] || patch -p1 -s -d "$to" < "$patch"; done
  echo "$pin" > "$to/.ready"
}

for name in parking_lot_core getrandom tokio mio socket2 ring libc peartube-soulseek peartube-native ubit; do source_of "$name"; done

export RUSTC=$RUST_WASIX/bin/rustc RUSTC_BOOTSTRAP=1
# Position-independent with exnref exceptions, as the rest of the program; the thread-local model of a program that loads nothing.
# A panic names its file: no folder of the computer that builds goes into the program.
export CARGO_TARGET_WASM32_WASMER_WASI_DL_RUSTFLAGS="-Z tls-model=local-exec --remap-path-prefix=$WORK=/build --remap-path-prefix=${CARGO_HOME:-$HOME/.cargo}=/cargo --remap-path-prefix=$RUST_WASIX=/rust"
# No second C++ runtime in an archive: the program links its own.
export CXXSTDLIB_wasm32_wasmer_wasi_dl=
export CC_wasm32_wasmer_wasi_dl=wasixcc CXX_wasm32_wasmer_wasi_dl=wasix++ AR_wasm32_wasmer_wasi_dl=llvm-ar

# The three libraries are one crate, `peartube-libs`, and so one archive: each archive of a Rust library holds std and what it depends on, and
# three of them do not link into one program. Each add-on's CMakeLists.txt (patched) links the same file.
# A crate in a folder of its own, for cargo writes the lock file beside the manifest and a source stays as it was fetched.
# -p keeps the times, so that cargo builds again only what changed.
copy_of() { # <from> <to>
  rm -rf "$2"; mkdir -p "$2"; cp -Rp "$1/." "$2/"
}
copy_of "$SRC/peartube-soulseek-bare" "$WORK/crate/soulseek"
copy_of "$SRC/peartube-ubit-bare" "$WORK/crate/ubit"
# The two crates stand apart from the workspace they are in, whose other members are not there to be read.
copy_of "$WORK/sources/peartube-native/crates/peartube-torrent" "$WORK/crate/torrent/peartube-torrent"
copy_of "$WORK/sources/peartube-native/crates/peartube-bt" "$WORK/crate/torrent/peartube-bt"
# A crate that is only an archive cannot be depended on.
for each in soulseek ubit; do sed -i 's/^crate-type = \["staticlib"\]$/crate-type = ["rlib"]/' "$WORK/crate/$each/Cargo.toml"; done
mkdir -p "$WORK/crate/libs/src"
cat > "$WORK/crate/libs/Cargo.toml" <<'TOML'
[package]
name = "peartube-libs"
version = "0.1.0"
edition = "2024"
license = "MIT"
publish = false

[lib]
crate-type = ["staticlib"]

[dependencies]
peartube-soulseek-bare-ffi = { path = "../soulseek" }
peartube-torrent = { path = "../torrent/peartube-torrent", features = ["c-abi"] }
peartube-ubit-bare-ffi = { path = "../ubit" }

[workspace]
TOML
# An archive takes the C functions of a dependency only when the crate is named.
printf 'extern crate peartube_soulseek_bare_ffi;\nextern crate peartube_torrent;\nextern crate peartube_ubit_bare_ffi;\n' > "$WORK/crate/libs/src/lib.rs"

# The patched sources in place of the published ones: one file, which tests/rust.sh reads too.
{
  echo '[patch.crates-io]'
  for each in parking_lot_core getrandom mio socket2 ring libc; do echo "$each = { path = \"$WORK/sources/$each\" }"; done
  echo "tokio = { path = \"$WORK/sources/tokio/tokio\" }"
  echo '[patch."https://github.com/ayooooo123/peartube-soulseek.git"]'
  echo "peartube-soulseek = { path = \"$WORK/sources/peartube-soulseek\" }"
  echo '[patch."https://github.com/ayooooo123/ubit.git"]'
  echo "ubit = { path = \"$WORK/sources/ubit\" }"
} > "$WORK/patches.toml"
config=(--config "$WORK/patches.toml")
# BW_LOCK=new resolves the crates again, to write the lock the pack keeps.
locked=--locked
if [ "${BW_LOCK:-}" = new ]; then locked=; else cp "$PACK/locks/peartube-libs.lock" "$WORK/crate/libs/Cargo.lock"; fi
CARGO_TARGET_DIR=$WORK cargo "${config[@]}" build $locked --release --target "$TARGET" -Z build-std=std,panic_abort --manifest-path "$WORK/crate/libs/Cargo.toml"
release=$WORK/$TARGET/release
[ -e "$release/libpeartube_libs.a" ] || { echo "libraries.sh: libpeartube_libs.a was not made" >&2; exit 1; }
cp "$WORK/sources/peartube-soulseek/soulseek/soulseek.h" "$WORK/include/"

# What cargo knows of each crate, for the notices: std's own are in a workspace of their own.
cargo "${config[@]}" metadata --format-version 1 --filter-platform "$TARGET" --manifest-path "$WORK/crate/libs/Cargo.toml" > "$WORK/metadata-libs.json"
cargo metadata --format-version 1 --filter-platform "$TARGET" --manifest-path "$RUST_WASIX/lib/rustlib/src/rust/library/Cargo.toml" > "$WORK/metadata-std.json"
node "$PACK/notices.mjs" "$WORK"/metadata-{libs,std}.json -- "$release/libpeartube_libs.a" > "$PACK/dist/libraries-notices.txt.new"
mv "$PACK/dist/libraries-notices.txt.new" "$PACK/dist/libraries-notices.txt"
