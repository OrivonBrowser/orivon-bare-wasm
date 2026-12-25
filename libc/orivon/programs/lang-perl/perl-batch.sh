#!/bin/bash
# Run by perl.sh in t/ of the built tree: perl-batch.sh <log> <test file>... runs them under one TEST on the host, and runs
# again, one at a time, those the run did not reach (a hang or a crash of TEST itself takes the rest of its batch).
log=$1; shift
run () { HOSTRUN_SECONDS=$1 HOSTRUN_ARGV0=./perl "$HOSTRUN" "$HOSTRUN_ROOT/perl" TEST "${@:2}" 2>&1; }
name () { echo "t/${1%.t}"; }  # as TEST prints it
run 600 "$@" > "$log"
for f; do
  grep -q "^$(name "$f") \.\.\." "$log" && ! grep -q "^$(name "$f") \.\.\.* *\$" "$log" && continue
  run 300 "$f" > "$log.one"; cat "$log.one" >> "$log"
  grep -qE "^$(name "$f") \.\.\.+ *(ok|FAILED|skip)" "$log.one" || echo "$(name "$f") ... FAILED--did not end" >> "$log"
done
