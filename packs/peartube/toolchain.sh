#!/bin/bash
# toolchain.sh: the pinned Rust toolchain for WASIX, with std's source and our patches to it, into $RUST_WASIX (default:
# rust-wasix beside the repository's own tools). Needs curl, git and a cargo of the machine's own. Running it again does nothing.
set -euo pipefail
PACK=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$PACK/../.." && pwd)
T=${RUST_WASIX:-${BW_TOOLS:-$ROOT/tools}/rust-wasix}
dep() { node -p "require('$PACK/deps.json').rust['$1']"; }
get() { curl -sSfL --retry 4 --retry-delay 2 -m 900 "$1"; }
pin=$(cat "$PACK/deps.json" "$PACK"/patches/rust/*.patch | sha256sum | cut -c1-64)
[ "$(cat "$T/.ready" 2>/dev/null)" = "$pin" ] && { echo "rust-wasix: there already in $T"; exit 0; }
rm -rf "$T" "$T.new"; mkdir -p "$T.new"
get "$(dep url)" > "$T.new/rust.tgz"
echo "$(dep sha256)  $T.new/rust.tgz" | sha256sum -c --quiet
tar xzf "$T.new/rust.tgz" -C "$T.new"; rm "$T.new/rust.tgz"
chmod +x "$T.new"/bin/* "$T.new"/lib/rustlib/*/bin/* 2>/dev/null || true
find "$T.new" -type f -name '*lld*' -exec chmod +x {} +
# std is built from source (-Z build-std), as the released one has the faults the patches name.
git clone -q --depth 1 --filter=blob:none --sparse --branch "$(dep ref)" "https://github.com/$(dep source)" "$T.new/source"
[ "$(git -C "$T.new/source" rev-parse HEAD)" = "$(dep commit)" ] || { echo "toolchain.sh: $(dep ref) is not $(dep commit)" >&2; exit 1; }
git -C "$T.new/source" sparse-checkout set library
mkdir -p "$T.new/source/library/backtrace"
get "https://codeload.github.com/rust-lang/backtrace-rs/tar.gz/$(dep backtrace)" | tar xz -C "$T.new/source/library/backtrace" --strip-components=1
for patch in "$PACK"/patches/rust/*.patch; do git -C "$T.new/source" apply "$patch"; done
mkdir -p "$T.new/lib/rustlib/src/rust"; mv "$T.new/source/library" "$T.new/lib/rustlib/src/rust/"; rm -rf "$T.new/source"
grep -q sock_addr_local "$T.new/lib/rustlib/src/rust/library/std/src/sys/net/connection/wasix.rs" || { echo "toolchain.sh: std is not patched" >&2; exit 1; }
mv "$T.new" "$T"; echo "$pin" > "$T/.ready"
echo "rust-wasix: ready in $T"
