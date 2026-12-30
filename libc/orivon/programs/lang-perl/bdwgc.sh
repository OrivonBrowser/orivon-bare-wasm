# The collector, built into $OUT/deps for the programs that stand on it; sourced by their recipes. It finds pointers only
# in memory, so WASIXCC_WASM_OPT_FLAGS=--spill-pointers is set for the whole build. It takes the stack to lie below
# the program's data, where scripts/wasm-ld puts it.
# A release of the collector knows WebAssembly only under Emscripten; this commit also knows WASI, without threads there.
GC_URL=https://codeload.github.com/ivmai/bdwgc/tar.gz/4e85a035d58d16a3050a05623698c8816bc26bae GC_SUM=a58666cf7f04dc2b8bb63b88aa5b4ffac966dbffb6e5ec4f1187364c768c8cc0
GC_DIR=bdwgc-4e85a035d58d16a3050a05623698c8816bc26bae
# It has no configure yet.
bdwgc () {
  export WASIXCC_WASM_OPT_FLAGS=--spill-pointers
  fetch $GC_URL $GC_SUM; [ -f "$OUT/src/$GC_DIR/configure" ] || { own "$OUT/src/$GC_DIR"; sandbox "$OUT/src/$GC_DIR" sh -c "./autogen.sh > autogen.log 2>&1"; }
  # The compiler names a Linux (-U__wasi__); the collector knows WebAssembly by WASI's macro, so it is named again.
  dep gc $GC_DIR $GC_URL $GC_SUM --with-libatomic-ops=none --disable-threads "CPPFLAGS=\"-D__wasi__\""
}
