# Sourced by each test script that can run in either Bare: in the program that was built, or, only when it is told IN=native, in the native one that BARE_NATIVE names.
# BARE_NATIVE alone changes nothing: set for one script, it would turn the next into a test of the wrong program. What runs is asked of the program itself, is the
# script's first line, and stands beside PASS or FAIL in its last. Needs ROOT.

# asked <native|wasix> <program>: what it says it is, such as `wasix-wasm32, Bare v1.40.2`
asked () {
  local folder; folder=$(mktemp -d)
  echo 'console.log(`${Bare.platform}-${Bare.arch}, Bare ${Bare.version}`)' > "$folder/ask.js"
  if [ "$1" = native ]; then timeout 60 "$2" "$folder/ask.js"; else timeout 120 "$ROOT/scripts/run.sh" --dir "$folder" "$2" /ask.js; fi 2> /dev/null < /dev/null
  rm -rf "$folder"
}

# runs_in <program>: sets RAN to the platform, and leaves BARE_NATIVE set only where the native one runs
runs_in () {
  local said program=${1:-}
  case ${IN:-wasix} in
    native) program=${BARE_NATIVE:?BARE_NATIVE names a native bare}; prlimit --pid $$ --core=1:1 2> /dev/null ;; # a core file of one that aborts is slow to write
    wasix) unset BARE_NATIVE; : "${SHIM:?SHIM names a checkout of orivon-shim}" ;;
    *) echo "IN is native or wasix, not $IN"; exit 64 ;;
  esac
  said=$(asked "${IN:-wasix}" "$program")
  RAN=${said%%,*}
  case ${IN:-wasix}:$RAN in
    wasix:wasix-*) ;; native:wasix-* | *:) echo "$program does not run as ${IN:-wasix}: it says '$said'"; echo FAIL; exit 1 ;; native:*) ;;
    *) echo "$program is $said, and wasix was asked for"; echo FAIL; exit 1 ;;
  esac
  echo "runs in $said: $program"
}
