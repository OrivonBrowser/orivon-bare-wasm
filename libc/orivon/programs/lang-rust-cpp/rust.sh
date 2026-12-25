#!/bin/bash
# A Rust program that uses libc, mio and tokio (rust/), built by the WASIX Rust toolchain against our C library.
#   rust.sh linux|wasm|test-linux|test-host
# What a developer does, after fetching the toolchain (fetch below) and the crate forks Cargo.toml names:
#   SYSROOT=<our sysroot of the build wanted>/lib/wasm32-wasi
#   RUSTC=<toolchain>/bin/rustc RUSTFLAGS="-C link-self-contained=no -C link-arg=$SYSROOT/crt1-command.o -L native=$SYSROOT" \
#     cargo build --release --target wasm32-wasmer-wasi
# Our library takes the place of the one the toolchain carries. The sysroot with exceptions ("sysroot-exnref-eh") has no
# fork(). One that has it ("sysroot") needs one more step on the program: wasm-opt --asyncify (--features fork here).
# Needs scripts/env.sh sourced, libc/dev.sh eh fork run, SHIM naming the host, and the cargo of rustup.
. "$(dirname "$0")/../lang2/common.sh"
OUT=${PROG_OUT:-$ROOT/build/programs-lang-rust-cpp}; mkdir -p "$OUT/dl" "$OUT/rust"
TAG=v2026-09-18.1%2Brust-1.97
SUM=b57356d9592fdf6aa7c3b65f83ad7b6c9879a99263b6337f04ee652c704cacd9
TC=$OUT/wasix-rust

fetch () {
  [ -x "$TC/bin/rustc" ] && return 0
  local file=$OUT/dl/wasix-rust.tar.gz
  [ -f "$file" ] || curl -sSfL --retry 3 --max-time 900 -o "$file" "https://github.com/wasix-org/rust/releases/download/$TAG/rust-toolchain-x86_64-unknown-linux-gnu.tar.gz"
  echo "$SUM  $file" | sha256sum -c - > /dev/null || exit 1
  mkdir -p "$TC" && tar xzf "$file" -C "$TC" && chmod +x "$TC"/bin/* "$TC"/lib/rustlib/*/bin/*
  rm -f "$TC"/lib/rustlib/x86_64-unknown-linux-gnu/bin/gcc-ld/.keep
  chmod -R +x "$TC"/lib/rustlib/x86_64-unknown-linux-gnu/bin
}

build () { # build <eh|fork>: $OUT/rust/<kind>.wasm, a program the host runs
  local kind=$1 sysroot=sysroot-exnref-eh features="" wasm
  [ $kind = fork ] && { sysroot=sysroot; features="--features fork"; }
  local lib=$ROOT/build/sysroots/$sysroot/lib/wasm32-wasi
  (cd "$HERE_R/rust" && RUSTC=$TC/bin/rustc CARGO_TARGET_DIR=$OUT/rust/target-$kind \
    RUSTFLAGS="-C link-self-contained=no -C link-arg=$lib/crt1-command.o -L native=$lib" \
    cargo build --release --locked --target wasm32-wasmer-wasi $features) || return 1
  wasm=$OUT/rust/target-$kind/wasm32-wasmer-wasi/release/rt.wasm
  if [ $kind = fork ]; then
    wasm-opt --asyncify -O1 --enable-threads --enable-bulk-memory --enable-mutable-globals --enable-sign-ext \
      --enable-nontrapping-float-to-int --enable-exception-handling --enable-reference-types "$wasm" -o "$OUT/rust/$kind.wasm"
  else cp "$wasm" "$OUT/rust/$kind.wasm"; fi
}
HERE_R=$(cd "$(dirname "$0")" && pwd)

linux () { (cd "$HERE_R/rust" && CARGO_TARGET_DIR=$OUT/rust/target-linux cargo build --locked); }
wasm () { fetch; build eh && build fork; }
run_linux () { mkdir -p "$OUT/rust/run-linux/tmp"; cp "$OUT/rust/target-linux/debug/rt" "$OUT/rust/run-linux/"; chmod -R a+rwX "$OUT/rust/run-linux"
  sandbox "$OUT/rust/run-linux" timeout -k 5 60 ./rt > "$OUT/rust/linux.out" 2>&1; }
test_linux () { linux && run_linux; cat "$OUT/rust/linux.out"; }
test_host () {
  local kind root
  test_linux > /dev/null; wasm
  for kind in eh fork; do
    root=$OUT/rust/run-$kind; rm -rf "$root"; mkdir -p "$root/tmp"; cp "$OUT/rust/$kind.wasm" "$root/rt"
    (cd "$root" && SHIM=$SHIM HOSTRUN_ROOT=$root HOSTRUN_SECONDS=60 timeout -k 5 90 "$HERE/hostrun" ./rt) > "$OUT/rust/$kind.out" 2>&1
    echo "== $kind: exit $?, differences from Linux"; diff "$OUT/rust/linux.out" "$OUT/rust/$kind.out"
  done
}
steps "$@"
