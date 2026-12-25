# Sourced by the kit's commands: where the kit is, and what the compiler needs to know about it. No path is kept anywhere:
# the folder may be moved at any time.
self=$0
while [ -h "$self" ]; do
  link=$(readlink "$self")
  case $link in /*) self=$link ;; *) self=$(dirname "$self")/$link ;; esac
done
KIT=$(cd "$(dirname "$self")/.." && pwd -P)
export WASIXCC_SYSROOT_PREFIX="$KIT/sysroots"
export WASIXCC_LLVM_LOCATION="$KIT/toolchain/llvm"
export WASIXCC_BINARYEN_LOCATION="$KIT/toolchain/binaryen"
# An asyncified build leaves a local for every value of a function: without a pass after it, a browser takes gigabytes.
export WASIXCC_WASM_OPT_FLAGS=${ORIVON_WASM_OPT_FLAGS:--O1}

die () { echo "$(basename "$0"): $*" >&2; exit 1; }
need_toolchain () { [ -x "$KIT/toolchain/wasixccenv" ] && [ -x "$KIT/toolchain/llvm/bin/clang" ] || die "the toolchain is not there yet: run \"$KIT/bin/orivon-setup\""; }
