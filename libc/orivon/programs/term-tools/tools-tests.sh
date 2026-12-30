#!/bin/bash
# tools-tests.sh <bzip2|jq|file> [linux] [host]: the tests of a program whose suite is not automake's, as one shell script
# run on this computer's Linux in the sandbox of libc/test.sh and then wholly inside the host. After <name>.sh and, for the
# host, ../term/bash.sh, coreutils.sh and diffutils.sh. SHIM may be a tab runner's (TABD_SOCKET set). Prints the lines that
# differ from Linux and a count.
. "$(dirname "$0")/../term/common.sh"
set +e
: "${SHIM:?SHIM names a checkout of orivon-shim}"
name=$1; shift
[ $# -gt 0 ] || set -- linux host
work=$OUT/tools-tests/$name
src=$(ls -d "$OUT"/src/*"$name"-[0-9]*/ | tail -1); src=${src%/}
prepare () { # prepare <side> <folder>: the program, its test files and facts.sh
  local side=$1 dir=$2 build=$OUT/$name-linux cc=cc
  [ $side = linux ] || build=$OUT/$name-wasm
  rm -rf "$dir"; mkdir -p "$dir"
  case $name in
    bzip2) cp "$build/bzip2" "$src"/sample?.ref "$src"/sample?.bz2 "$dir/"
      cat > "$dir/facts.sh" <<'EOT'
say () { "${@:2}"; echo "$1: $?"; }
for n in 1 2 3; do
  ./bzip2 -$n < sample$n.ref > out$n.bz2; say "compress $n" cmp sample$n.bz2 out$n.bz2
  s=; [ $n = 3 ] && s=s
  ./bzip2 -d$s < sample$n.bz2 > out$n; say "decompress $n" cmp sample$n.ref out$n
done
cp sample1.ref f; say "in place" ./bzip2 f; say "test" ./bzip2 -t f.bz2; say "and back" ./bzip2 -d f.bz2; say "same" cmp f sample1.ref
ln f g; ./bzip2 g 2>&1; echo "a file with two names: $?"
ln -s f l; ./bzip2 l 2>&1; echo "a symbolic link: $?"
touch -d '2001-02-03 04:05:06' f; chmod 640 f; rm g; ./bzip2 f; stat -c '%a %Y' f.bz2
head -c 100 sample1.bz2 > cut.bz2; ./bzip2 -t cut.bz2 > /dev/null 2>&1; echo "cut short: $?"
./bzip2 -c sample1.ref | ./bzip2 -dc | cmp - sample1.ref; echo "pipe: $? ${PIPESTATUS[*]}"
EOT
      ;;
    jq) cp "$build/jq" "$dir/"; cp -r "$src/tests" "$dir/"
      cat > "$dir/facts.sh" <<'EOT'
export PAGER=less
for t in jq man onig manonig base64 optional; do
  ./jq -L tests/modules --run-tests tests/$t.test > out 2>&1; st=$?
  echo "$t: $st $(tail -n 1 out)"; grep -E '^\*\*\*' out | head -n 20
done
echo '{"a":[1,2,3]}' | ./jq -c '.a|map(.*2)'
./jq -n 'now > 0, (env.HOME | type), ([inputs] | length)'
printf '1 2 3' | ./jq -s add
./jq -n --arg a x --slurpfile s tests/modules/data.json '$a' ; echo "slurpfile: $?"
./jq -n 'input' 2>&1 < /dev/null; echo "no input: $?"
./jq . 2>&1 <<< '{'; echo "bad input: $?"
TZ=UTC ./jq -rn '0 | strftime("%Y-%m-%dT%H:%M:%S %Z"), (1700000000 | localtime | mktime), (now | strflocaltime("%z"))'
EOT
      ;;
    file) cp "$build/src/file" "$dir/"; cp "$build/magic/magic.mgc" "$dir/"
      cp "$src"/tests/*.testfile "$src"/tests/*.result "$dir/"; cp "$src"/tests/*.magic "$src"/tests/*.flags "$dir/" 2> /dev/null
      if [ $side = linux ]; then $cc -w -I"$build/src" "$src/tests/test.c" "$build/src/.libs/libmagic.a" -lm -o "$dir/test"
      else (wasm_env; WASIXCC_RUN_WASM_OPT=yes wasixcc $CFLAGS -I"$build/src" "$src/tests/test.c" "$build/src/.libs/libmagic.a" -o "$dir/test"); fi
      cat > "$dir/facts.sh" <<'EOT'
for f in *.testfile; do
  t=${f%.testfile}; m=
  for j in "$t"*.magic; do [ -f "$j" ] && m=${m:+$m:}$j; done
  [ -n "$m" ] || m=$PWD/magic.mgc
  o=-e; [ -f "$t.flags" ] && o=$o$(cat "$t.flags")
  if TZ=UTC MAGIC=$m ./test "$o" "$f" "$t.result" > out 2>&1; then echo "$t: ok"; else echo "$t: $? $(tail -n 3 out | cut -c1-200)"; fi
done
export MAGIC=$PWD/magic.mgc
echo abc > t; ./file -b t; ./file -bi t; : > e; ./file -b e; mkdir d; ./file -b d; ln -s t l; ./file -b l; ./file -bL l
mkfifo p; ./file -b p; ./file -b /dev/null; printf 'abc\n' | ./file -b -; ./file -b nothing; echo "$?"
EOT
      ;;
  esac
}
for side; do
  dir=$work/$side; log=$work/$side.log
  if [ $side = linux ]; then
    prepare linux "$dir"; [ "$(id -u)" != 0 ] || chown -R orv "$work"
    TEST_ENV= timeout -k 5 600 bash "$ROOT/libc/test.sh" --run "$dir" bash -c 'export PATH=/usr/bin:/bin LC_ALL=C; bash facts.sh' < /dev/null > "$log" 2>&1
  else
    prepare wasm "$dir"; mkdir -p "$dir/bin" "$dir/tmp"
    for p in cat cmp cp ln chmod touch stat head tail rm mkdir mkfifo grep cut; do cp "$OUT/bin-wasm/$p" "$dir/bin/"; done
    [ "$(id -u)" != 0 ] || chown -R orv "$work"
    timeout -k 5 ${TEST_SECONDS:-900} node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$dir" --env PATH=/bin --env HOME=/tmp \
      --env TMPDIR=/tmp --env LC_ALL=C --path /bin/bash --argv0 bash "$OUT/bash-wasm/bash" /facts.sh < /dev/null > "$log" 2>&1
    echo "$name host: status $?"
  fi
done
[ -s "$work/linux.log" ] && [ -s "$work/host.log" ] || exit 0
diff "$work/linux.log" "$work/host.log" | grep '^[<>]' | sed 's/^/DIFF /'
echo "RESULT $name: $(diff "$work/linux.log" "$work/host.log" | grep -c '^<') of $(wc -l < "$work/linux.log") lines Linux prints are not printed here"
