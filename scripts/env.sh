# Source it: the toolchain of scripts/toolchain.sh and the one build this repository makes (exceptions, position-independent).
# BW_SYSROOTS names another sysroot prefix, such as the one libc/build.sh writes.
_bw=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd); export BW_ROOT=$_bw BW_TOOLS=${BW_TOOLS:-$_bw/tools}
export WASIXCC_SYSROOT_PREFIX=${BW_SYSROOTS:-$BW_TOOLS/sysroots} WASIXCC_LLVM_LOCATION=$BW_TOOLS/llvm WASIXCC_BINARYEN_LOCATION=$BW_TOOLS/binaryen
export WASIXCC_PIC=yes WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_RUN_WASM_OPT=no
# A build with fork goes through asyncify, which leaves a local for every value of a function: without an optimisation pass after
# it, one large function has tens of thousands, and a browser takes gigabytes to compile it. A link with no -O would get none.
export WASIXCC_WASM_OPT_FLAGS=-O1
export PATH=$BW_TOOLS/bin:$BW_TOOLS/llvm/bin:$BW_TOOLS/binaryen/bin:$PATH
