#!/bin/bash
# licenses-check.sh <include folder> <licenses folder>: fails, naming the file, when a header with a copyright line has no line in
# <licenses>/README (header <pattern> | <words of its notice> | <texts>), or when a text that a line names is not there.
set -uf
include=$1 licenses=$2 bad=0
trim () { local s=$1; s=${s#"${s%%[![:space:]]*}"}; printf '%s' "${s%"${s##*[![:space:]]}"}"; }
patterns=() markers=()
while IFS='|' read -r pattern marker texts; do
  patterns+=("$(trim "${pattern#header }")"); markers+=("$(trim "$marker")")
  for text in $texts; do [ -s "$licenses/$text" ] || { echo "licenses-check: $text, named in README, is not there" >&2; bad=1; }; done
done < <(grep '^header ' "$licenses/README")
while IFS= read -r file; do
  relative=${file#"$include"/} covered=no
  for i in "${!patterns[@]}"; do
    case $relative in ${patterns[i]}) grep -qF -- "${markers[i]}" "$file" && { covered=yes; break; } ;; esac
  done
  [ $covered = yes ] || { echo "licenses-check: $relative has a copyright line and no line in licenses/README covers it" >&2; bad=1; }
done < <(grep -rliE 'copyright.{0,40}(19|20)[0-9]{2}|copyright *(\(c\)|©)|\(c\) *(19|20)[0-9]{2}|^[ /*#]*copyright:' "$include" | LC_ALL=C sort)
exit $bad
