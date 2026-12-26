#!/bin/bash
# rust.sh: each Rust library's own tests as WASIX programs on the host: peartube-soulseek, peartube-torrent, peartube-bt and ubit, with the
# patched sources and the toolchain a pack build leaves. Needs SHIM, node, ffmpeg and ffprobe, `. scripts/env.sh` with BW_SYSROOTS set (the
# tests link the program's C library, not the toolchain's), and libraries.sh to have run. WORK: its cargo folder.
set -u
PACK=$(cd "$(dirname "$0")/.." && pwd); ROOT=$(cd "$PACK/../.." && pwd)
WORK=${WORK:-$ROOT/build/bare/cargo}; RUST_WASIX=${RUST_WASIX:-${BW_TOOLS:-$ROOT/tools}/rust-wasix}
[ -e "$WORK/patches.toml" ] || { echo "rust.sh: no $WORK/patches.toml: build the pack first" >&2; exit 1; }
libc=$WASIXCC_SYSROOT_PREFIX/sysroot-exnref-ehpic/lib/wasm32-wasi
out=$WORK/tests; mkdir -p "$out"
# A copy of the toolchain whose test programs link our C library. Without __main_void.o, which wants a C main.
rm -rf "$out/rust"; cp -a "$RUST_WASIX" "$out/rust"
self=$out/rust/lib/rustlib/wasm32-wasmer-wasi-dl/lib/self-contained
for each in "$self"/*; do [ ! -e "$libc/$(basename "$each")" ] || cp "$libc/$(basename "$each")" "$each"; done
llvm-ar d "$self/libc.a" __main_void.o
export RUSTC=$out/rust/bin/rustc RUSTC_BOOTSTRAP=1 CXXSTDLIB_wasm32_wasmer_wasi_dl=
export CC_wasm32_wasmer_wasi_dl=wasixcc CXX_wasm32_wasmer_wasi_dl=wasix++ AR_wasm32_wasmer_wasi_dl=llvm-ar
# ubit's archive of C++ does not name its runtime (the program links its own): a test program is given it here.
export CARGO_TARGET_WASM32_WASMER_WASI_DL_RUSTFLAGS="-Z tls-model=local-exec -C link-arg=$libc/libc++.a -C link-arg=$libc/libc++abi.a -C link-arg=$libc/libunwind.a"

relay= failed=0
trap '[ -z "$relay" ] || kill "$relay"' EXIT
for suite in "soulseek $WORK/sources/peartube-soulseek" "torrent $WORK/crate/torrent/peartube-torrent --features c-abi" "bt $WORK/crate/torrent/peartube-bt" "ubit $WORK/sources/ubit"; do
  set -- $suite; name=$1 from=$2; shift 2
  crate=$out/$name/$(basename "$from"); rm -rf "$out/$name"; mkdir -p "$crate"; cp -a "$from/." "$crate/"
  [ "$name" != torrent ] || cp -a "$WORK/crate/torrent/peartube-bt" "$out/$name/"
  # The versions the archive was built with.
  cp "$PACK/locks/peartube-libs.lock" "$crate/Cargo.lock"
  if ! cargo --config "$WORK/patches.toml" test --no-run --release "$@" --target wasm32-wasmer-wasi-dl -Z build-std=std,panic_abort,test \
    --manifest-path "$crate/Cargo.toml" --target-dir "$out/target-$name" > "$out/$name.build.log" 2>&1; then
    echo "FAIL $name: does not build"; grep -E '^error|rust-lld: error' "$out/$name.build.log" | head -5; failed=1; continue
  fi
  for program in $(sed -n 's/.*Executable .*(\(.*\.wasm\))$/\1/p' "$out/$name.build.log"); do
    guest=$out/$name/root; rm -rf "$guest"; mkdir -p "$guest/tmp" "$guest/bin"
    env=()
    if [ "$name" = ubit ]; then
      # STAND-IN: ffmpeg and ffprobe, which its tests run to make their media and to check what came out.
      wasixcc -O2 "$PACK/tests/ffmpeg/relay.c" -o "$guest/bin/ffmpeg" && cp "$guest/bin/ffmpeg" "$guest/bin/ffprobe" && chmod +x "$guest"/bin/*
      [ -z "$relay" ] || kill "$relay"
      node "$PACK/tests/ffmpeg/relay.mjs" "$guest" > "$out/relay.port" & relay=$!
      sleep 1; env=(--env PATH=/bin --env "FFMPEG_RELAY=$(cat "$out/relay.port")")
    fi
    log=$out/$name.$(basename "$program" .wasm).log
    timeout 200 "$ROOT/scripts/run.sh" --dir "$guest" --env TMPDIR=/tmp ${env[@]+"${env[@]}"} "$program" > "$log" 2>&1; status=$?
    result=$(grep -E '^test result' "$log" | tail -1)
    if [ $status = 0 ] && [ -n "$result" ]; then echo "PASS $name $(basename "$program" .wasm): ${result#test result: ok. }"
    else failed=1; echo "FAIL $name $(basename "$program" .wasm): status $status"; grep -m5 -A3 'panicked\|FAILED' "$log"; fi
  done
done
exit $failed
