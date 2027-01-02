#!/bin/bash
# toolchain.sh: fetches the compiler page/build.sh uses, a wasi-sdk, and binaryen's wasm-opt, each by its version and its hash, into tools/page/. Linux
# x86_64. Running it again does nothing.
set -euo pipefail
T=$(cd "$(dirname "$0")/.." && pwd)/tools/page
G=https://github.com/WebAssembly

get() { # <folder> <address> <sha256>
  [ ! -d "$T/$1" ] || return 0
  local new
  mkdir -p "$T"; new=$(mktemp -d "$T/.new.XXXX")
  curl -sSfL --retry 4 --retry-delay 2 -m 1200 -o "$new/archive" "$2"
  echo "$3  $new/archive" | sha256sum -c --quiet || { rm -rf "$new"; echo "toolchain: $2 is not the pinned one" >&2; exit 1; }
  mkdir "$new/out"; tar xzf "$new/archive" -C "$new/out" --strip-components=1
  mv "$new/out" "$T/$1"; rm -rf "$new"
}

get wasi-sdk $G/wasi-sdk/releases/download/wasi-sdk-34/wasi-sdk-34.0-x86_64-linux.tar.gz b761e3a0721dbae9c09a0059e5fdb2bf917d1b4a8a7b430fb3b5aafb0984b2c4
get binaryen $G/binaryen/releases/download/version_133/binaryen-version_133-x86_64-linux.tar.gz 2dc9c7813f5375db93d96ead4b78222fcc3e2677bbb832297af4797782a37489
echo "toolchain: ready in $T"
