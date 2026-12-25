#!/bin/bash
# run.sh [wasix-run options] <program.wasm> [args]: runs a program on Orivon's WASIX host in plain Node. SHIM names a checkout of
# orivon-shim (v0.6.0 or later) with its node_modules; ORIVON_WASIX_TRACE=1 prints each call.
set -eu
: "${SHIM:?SHIM names a checkout of orivon-shim}"
exec node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" "$@"
