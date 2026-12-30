# busybox 1.37.0, unpatched, with its defaults less what needs headers no site has (tc) and the x86 instructions of its hashes. Its own tests are in
# testsuite/ of the source: `runtest` there, with busybox, its .config and a shell beside it.
#   busybox.sh [linux] [wasm]
. "$(dirname "$0")/common.sh"
fetch b/busybox/busybox_1.37.0.orig.tar.bz2 3311dff32e746499f4df0d5df04d7eb396382d7e108bb9250e7b519b837043a4
build () {
  local dir=$OUT/busybox-$KIND o
  rm -rf "$dir"; cp -a "$OUT/src/busybox-1.37.0" "$dir"
  # busybox links parts together with `ld -nostdlib -r`, which wasm-ld does not take.
  printf '#!/bin/bash\na=(); for x; do [ "$x" = -nostdlib ] || a+=("$x"); done\nexec wasm-ld "${a[@]}"\n' > "$dir/ld-wrap"; chmod +x "$dir/ld-wrap"
  (cd "$dir" && make -s defconfig > configure.log
   for o in TC EXTRA_COMPAT PAM SELINUX SHA1_HWACCEL SHA256_HWACCEL; do sed -i "s/^CONFIG_$o=y/# CONFIG_$o is not set/" .config; done
   if [ "$KIND" = linux ]; then make -j"$JOBS" > make.log 2>&1
   else WASIXCC_RUN_WASM_OPT=yes make -j"$JOBS" CC="wasixcc -D_GNU_SOURCE" LD="$dir/ld-wrap" AR=llvm-ar STRIP=true SKIP_STRIP=y > make.log 2>&1; fi)
}
each build "$@"
