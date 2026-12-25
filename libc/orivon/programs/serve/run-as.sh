#!/bin/bash
# run-as.sh <root> <program.wasm> <argv0> [args]: runs a program on the host with the environment, the working folder and the
# arguments it was started with, a path under <root> turned into the guest's path to it.
root=$1 file=$2 argv0=$3; shift 3
envs=(--env ORIVON_GUEST=1)
while IFS= read -r -d '' pair; do
  case $pair in _=*|SHLVL=*|OLDPWD=*|PWD=*|ORIVON_GUEST=*|BASH_FUNC_*) ;; *) envs+=(--env "${pair//"$root\/"/\/}") ;; esac
done < <(env -0)
# A root may hold a folder at this computer's own path of it (a bind mount): there a path means the same on both sides.
cwd=/; case $PWD/ in "$root"/*) cwd=${PWD#"$root"}; cwd=${cwd:-/} ;; *) [ ! -d "$root$PWD" ] || cwd=$PWD ;; esac
args=(); for arg in "$@"; do args+=("${arg//"$root\/"/\/}"); done
# ORIVON_HOST_PROCESS: a suite that signals a server or reads its number from the log sees this computer's.
exec "${NODE:-node}" --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" ${ORIVON_HOST_PROCESS:+--host-process} --dir "$root" --cwd "$cwd" --argv0 "${argv0//"$root\/"/\/}" --path "${file//"$root\/"/\/}" "${envs[@]}" "$file" ${args[@]+"${args[@]}"}
