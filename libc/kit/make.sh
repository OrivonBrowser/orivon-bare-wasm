#!/bin/bash
# make.sh <out> [platform...]: the archives a developer downloads, <out>/orivon-wasix-<version>-<platform>.tar.xz for
# linux-x64, darwin-arm64 and darwin-x64. Each holds the sysroots of every build libc/dev.sh makes, the kit's commands, the
# mended wrappers of scripts/ and the licences; the compiler itself is fetched by the kit's bin/orivon-setup, by the pins of
# libc/kit/pins. The sysroots are the same on every platform. The same source gives the same bytes. Runs on Linux, after
# scripts/toolchain.sh. VERSION names the commit of this repository it was made from, so a checkout with a change that is not
# committed is refused, and the library is built from its source fetched and patched anew. KIT_KEEP=1 leaves the unpacked trees in <out> too.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd); KITSRC=$ROOT/libc/kit
out=${1:?make.sh <out> [linux-x64 darwin-arm64 darwin-x64]}; shift
# First of all: what is built from a changed checkout has a source nobody can find again.
source=$(git -C "$ROOT" rev-parse --verify -q HEAD) && changed=$(git -C "$ROOT" status --porcelain --untracked-files=all) ||
  { echo "make.sh: $ROOT is no checkout of the repository, so the kit could not name its source" >&2; exit 1; }
[ -z "$changed" ] || { printf 'make.sh: the kit names the commit it is made from, and these are not in %s:\n%s\n' "$source" "$changed" >&2; exit 1; }
[ $# -gt 0 ] || set -- linux-x64 darwin-arm64 darwin-x64
export BW_TOOLS=${BW_TOOLS:-$ROOT/tools}
[ -d "$BW_TOOLS/sysroots" ] || { echo "make.sh: no toolchain in $BW_TOOLS: run scripts/toolchain.sh" >&2; exit 1; }
. "$ROOT/scripts/env.sh"
mkdir -p "$out"; out=$(cd "$out" && pwd)
version=$(cat "$KITSRC/version")

# The builds are those dev.sh knows: no list of its own.
kinds=$(sed -n 's/^ *\([a-z0-9]*\)) root=\(sysroot[a-z0-9-]*\);.*/\1/p' "$ROOT/libc/dev.sh" | tr '\n' ' ')
[ -n "$kinds" ] || { echo "make.sh: found no build in libc/dev.sh" >&2; exit 1; }
# The wrappers are those toolchain.sh installs over the compiler's own tools.
wrappers=$(grep -o '\$ROOT/scripts/[a-z0-9-]*"' "$ROOT/scripts/toolchain.sh" | sed 's|.*/||; s|"||' | sort -u)
pinned () { sed -n "s/.*\b$1=\([^ ]*\).*/\1/p" "$ROOT/scripts/toolchain.sh" | head -1; }
wasixcc=$(pinned WASIXCC) llvm=$(pinned LLVM) binaryen=$(pinned BINARYEN)
for want in "download/$wasixcc/wasixcc" "download/$llvm/LLVM" "version_$binaryen/binaryen"; do
  grep -q "$want" "$KITSRC/pins" || { echo "make.sh: libc/kit/pins does not pin what scripts/toolchain.sh does ($want)" >&2; exit 1; }
done

stage=$(mktemp -d "${TMPDIR:-/tmp}/orivon-kit.XXXXXX"); trap 'rm -rf "${stage:?}"' EXIT
# Nothing an earlier build left: not its tree, which source.sh would leave alone, and not the wrappers of another commit.
bash "$ROOT/scripts/toolchain.sh" > /dev/null
bash "$ROOT/libc/source.sh" --fresh > /dev/null
for kind in $kinds; do rm -rf "${ROOT:?}/build/llvm/$kind" "${ROOT:?}/build/dev/$kind"; done
# shellcheck disable=SC2086
OUT=$stage/sysroots bash "$ROOT/libc/dev.sh" $kinds

# Rust's standard library over the library just built, the same on every platform.
INCLUDE=$stage/sysroots/sysroot-exnref-eh/include bash "$KITSRC/rust/build.sh" "$stage/rust"

src=$ROOT/src/wasix-libc
patches=$(cd "$ROOT/libc" && find patches orivon -type f ! -path '*/tests/*' ! -path 'orivon/programs/*' ! -name '*.md' | LC_ALL=C sort | xargs sha256sum | sha256sum | cut -d' ' -f1)
commit=$(node -p "require('$ROOT/deps.json').libraries['wasix-libc'].commit")
ref=$(node -p "require('$ROOT/deps.json').libraries['wasix-libc'].ref")

[ "$(git -C "$ROOT" rev-parse HEAD)" = "$source" ] && [ -z "$(git -C "$ROOT" status --porcelain --untracked-files=all)" ] ||
  { echo "make.sh: the checkout changed while the library was built" >&2; exit 1; }
for platform in "$@"; do
  grep -q "^$platform " "$KITSRC/pins" || { echo "make.sh: no pinned compiler for $platform" >&2; exit 1; }
  name=orivon-wasix-$version-$platform; top=$stage/$name
  mkdir -p "$top"/{bin,libexec,share,licenses}
  cp -a "$KITSRC/bin/." "$top/bin/"
  cp "$KITSRC/libexec/env.sh" "$KITSRC/libexec/rust-ld" "$KITSRC/libexec/rustc" "$top/libexec/"; ln -s rustc "$top/libexec/rustdoc"
  grep "^$platform " "$KITSRC/pins" > "$top/libexec/pins"
  grep "^$platform " "$KITSRC/pins-rust" > "$top/libexec/pins-rust" || true
  for w in $wrappers; do cp "$ROOT/scripts/$w" "$top/libexec/$w"; done
  cp "$KITSRC"/share/* "$top/share/"
  cp "$KITSRC/GUIDE.md" "$top/"
  cp -r "$KITSRC/examples" "$top/"
  cp -a "$stage/sysroots" "$top/sysroots"
  cp -a "$stage/rust" "$top/rust"

  cp "$src/LICENSE" "$top/licenses/wasix-libc-LICENSE"
  for f in APACHE APACHE-LLVM MIT; do cp "$src/LICENSE-$f" "$top/licenses/wasix-libc-LICENSE-$f"; done
  cp "$src/libc-bottom-half/cloudlibc/LICENSE" "$top/licenses/cloudlibc-LICENSE"
  cp "$src/libc-top-half/musl/COPYRIGHT" "$top/licenses/musl-COPYRIGHT"
  cp "$KITSRC"/licenses/* "$top/licenses/"
  for f in APACHE MIT; do cp "$stage/rust/libc/LICENSE-$f" "$top/licenses/rust-libc-LICENSE-$f"; done
  cp "$ROOT/build/rust/COPYRIGHT-library.html" "$top/licenses/rust-library-COPYRIGHT.html"
  include=$top/sysroots/sysroot-exnref-eh/include
  cp "$include/compat/x86/LICENSE.emscripten" "$top/licenses/emscripten-LICENSE.txt"
  cp "$include/compat/simde/COPYING" "$top/licenses/simde-COPYING.txt"
  # A header's own notice, where that is its licence's text: its first comment that names a copyright or grants a right.
  for h in linux/fuse.h:fuse linux/can.h:can linux/nl80211.h:nl80211 linux/rfkill.h:rfkill linux/soundcard.h:soundcard linux/virtio_net.h:virtio_net linux/virtio_config.h:virtio_config sys/queue.h:queue; do
    awk '/\/\*/ { inside = 1; block = "" } inside { block = block $0 "\n" } inside && /\*\// { inside = 0; if (block ~ /opyright|Redistribution|Permission/) { printf "%s", block; exit } }' "$include/${h%:*}" > "$top/licenses/notice-${h#*:}.txt"
  done
  # The inverse complex functions in libc.a, whose authors musl's own notice does not name.
  sed -n '1,/\*\//p' "$src/libc-top-half/musl/src/complex/casinh.c" > "$top/licenses/notice-catrig.txt"
  grep -q 'Redistributions in binary form' "$top/licenses/notice-catrig.txt" || { echo "make.sh: casinh.c no longer begins with its licence" >&2; exit 1; }
  for d in "$top"/sysroots/*/include; do bash "$KITSRC/licenses-check.sh" "$d" "$top/licenses" || exit 1; done
  for f in "$ROOT"/LICENSE* "$ROOT"/NOTICE*; do [ ! -f "$f" ] || cp "$f" "$top/licenses/orivon-${f##*/}"; done

  cat > "$top/VERSION" <<END
orivon-wasix $version
platform $platform
builds ${kinds% }
wasix-libc $ref $commit
changes sha256 $patches
source https://github.com/OrivonBrowser/orivon-bare-wasm $source
abi wasm32 WASIX, exnref exceptions, host call orivon_32v1.syscall (Linux's asm-generic numbers)
wasixcc $wasixcc
llvm $llvm
binaryen $binaryen
END

  # Nothing of this computer may be in it.
  found=$(cd "$top" && grep -r -a -l -F -e "$ROOT" -e "$BW_TOOLS" -e "$stage" . || true)
  # /home/xyz is in an example of Rust's own documentation, which its libraries hold.
  found+=$(cd "$top" && grep -r -a -o -E '/(home|Users|root)/[A-Za-z0-9._-]+/' . | grep -v ':/home/xyz/$' | sort -u | head -5 || true)
  [ -z "$found" ] || { echo "make.sh: an absolute path of this computer is in: $found" >&2; exit 1; }
  [ -z "$(find "$top" -type l -lname '/*')" ] || { echo "make.sh: a link to an absolute path in $name" >&2; exit 1; }

  (cd "$stage" && find "$name" -print0 | LC_ALL=C sort -z |
    tar --create --no-recursion --null -T - --format=gnu --mtime=@0 --owner=0 --group=0 --numeric-owner --mode='u+rwX,go+rX,go-w' |
    xz -T1 -6 > "$out/$name.tar.xz")
  [ -z "${KIT_KEEP:-}" ] || cp -a "$top" "$out/"
  (cd "$out" && sha256sum "$name.tar.xz" > "$name.tar.xz.sha256")
  echo "$out/$name.tar.xz: $(stat -c %s "$out/$name.tar.xz") bytes"
done
