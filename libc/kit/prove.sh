#!/bin/bash
# prove.sh <archive> <shim package> [work folder]: the kit as a developer who has only the archive gets it. It runs every
# command of the archive's GUIDE.md and writes its example files, then what the guide does not: bash, the answers of
# config.site, a kit in a path with a blank, and the messages of a wrong build. <shim package> is the orivon-shim package to
# install, a tarball (`npm pack`) or a name. It needs what GUIDE.md says a developer has, and cargo, cmake, meson, ninja and
# pkg-config; the network, for the sources and, without ORIVON_DOWNLOADS, the compiler. On a system that is not clean, start it
# with `env -i PATH=<node>:/usr/bin:/bin` to keep this computer's own settings out. Prints PASS or FAIL for each thing.
set -u
here=$(cd "$(dirname "$0")" && pwd)
archive=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); shim=$2
[ ! -f "$shim" ] || shim=$(cd "$(dirname "$shim")" && pwd)/$(basename "$shim")
work=${3:-$(mktemp -d "${TMPDIR:-/tmp}/orivon-prove.XXXXXX")}; mkdir -p "$work/home" "$work/guide" "$work/more" "$work/with a blank"
work=$(cd "$work" && pwd); name=$(basename "$archive" .tar.xz)
export HOME=$work/home npm_config_prefix=$work/home/npm
export PATH=$work/home/npm/bin:$PATH
failed=0
check () { if grep -q -F -- "$2" "$1"; then echo "PASS $3"; else echo "FAIL $3: no \"$2\" in $1"; failed=1; fi; }

cp "$archive" "$work/guide/"
tar -xOf "$archive" "$name/GUIDE.md" > "$work/GUIDE.md"
# The fenced blocks of the guide, in order: bash blocks are commands, a block that begins with "file: <path>" is that file.
awk '
  /^```/ { if (inside) { if (file != "") print "ORIVON_EOF"; inside = 0; file = ""; next } language = substr($0, 4); inside = 1; first = 1; next }
  inside && first { first = 0; if (language != "bash" && match($0, /file: /)) { file = substr($0, RSTART + 6); printf "mkdir -p \"$(dirname %s)\"; cat > %s <<\047ORIVON_EOF\047\n", file, file } }
  inside && (language == "bash" || file != "") { print }
' "$work/GUIDE.md" | sed "s|orivon-shim|$shim|g" > "$work/guide.sh"
# The first program is timed: from the archive on disk to its output.
sed -i 's|^\(npx --yes .*hello\.wasm\)$|\1\necho "first program after $(( $(date +%s) - ORIVON_STARTED )) s"|' "$work/guide.sh"
(cd "$work/guide" && ORIVON_STARTED=$(date +%s) bash -e -x "$work/guide.sh") > "$work/guide.log" 2>&1
status=$?
[ $status = 0 ] && echo "PASS every command of the guide" || { echo "FAIL the guide stopped with $status"; tail -20 "$work/guide.log"; failed=1; }
grep '^first program after' "$work/guide.log"
grep -c '^hello from WebAssembly' "$work/guide.log" | grep -q '^3$' && echo "PASS hello, by npx, by the installed command and with notes on" || { echo "FAIL hello three times"; failed=1; }
for want in "in the child" "in the parent" "caught" "zlib 1.3.1, crc" "dash says 42" "cmake, zlib 1.3.1" "meson, zlib 1.3.1" "the plugin says 42" "the child asks the plugin: 42" "rust, a thread says 36" "rust, a panic is caught: true" "rust, in the child" "rust, the child ended with 0"; do check "$work/guide.log" "$want" "guide: $want"; done

export PATH=$work/guide/$name/bin:$PATH ORIVON_PREFIX=$work/guide/deps
cd "$work/more" || exit 1
{ curl -fsSL -o bash.tar.gz http://archive.ubuntu.com/ubuntu/pool/main/b/bash/bash_5.3.orig.tar.xz && tar -xf bash.tar.gz &&
  cd bash-5.3 && ORIVON_BUILD=fork orivon-configure --without-bash-malloc --disable-readline && make -j2; } > "$work/bash.log" 2>&1
wasix-run "$work/more/bash-5.3/bash" -c 'x=$(echo from a subshell); (echo "bash says $x")' > "$work/bash.out" 2>&1
check "$work/bash.out" "bash says from a subshell" "bash, autoconf and fork"

cd "$work/more" || exit 1
kit=$work/guide/$name
cp "$work/guide/forks.c" .
orivon-cc forks.c -o wrong.wasm > "$work/wrong.log" 2>&1
check "$work/wrong.log" "ORIVON_BUILD=fork" "fork in a build without it names the build"
orivon-cc -shared "$work/guide/plugin.c" -o wrong.so > "$work/wrong.log" 2>&1
check "$work/wrong.log" "ORIVON_BUILD=pic" "a shared library in a static build names the build"

# Every answer of config.site is what the host measures.
tar -xOf "$archive" "$name/share/config.site" | sed -n 's/^: ${\([^=]*\)=\(.*\)}$/\1=\2/p' > "$work/said"
ORIVON_BUILD=fork orivon-cc "$here/tests/config-site.c" -O1 -w -o site.wasm > "$work/site.log" 2>&1
wasix-run site.wasm > "$work/measured" 2>&1
if diff "$work/said" "$work/measured" > "$work/site.diff"; then echo "PASS config.site: $(wc -l < "$work/said") answers measured on the host"; else echo "FAIL config.site"; cat "$work/site.diff"; failed=1; fi

# What the kit mends around the Rust compiler. The guide's own commands set it up.
cp -r "$here/tests/rust" "$work/more/rust" && (cd "$work/more/rust" && orivon-cargo run --release) > "$work/rust.log" 2>&1
for want in "wrapped true" "lock 1" "sender 127.0.0.1:47201" "loopback true" "a free port true" "descriptor true" "locked true" "mode 600" "child 3 out" "ignored true" "wait ends by the wake true"; do check "$work/rust.log" "$want" "rust: $want"; done

# The kit where its path has a blank.
cd "$work/with a blank" || exit 1
tar -xf "$archive" && ORIVON_DOWNLOADS=${ORIVON_DOWNLOADS:-} "./$name/bin/orivon-setup" > "$work/blank.log" 2>&1
(export PATH="$work/with a blank/$name/bin:$(echo "$PATH" | tr : '\n' | grep -v "^$kit/bin\$" | paste -sd:)"; unset ORIVON_PREFIX
  mkdir -p "$work/more/blank" && cd "$work/more/blank" && cp -r "$work/guide/"{forks.c,exceptions.cpp,plugin.c,host.c,dash.tar.gz,cmake-app,meson-app} . && export ORIVON_PREFIX=$work/guide/deps &&
  orivon-c++ exceptions.cpp -o e.wasm && wasix-run e.wasm && ORIVON_BUILD=fork orivon-cc forks.c -o f.wasm && wasix-run f.wasm &&
  mkdir -p plugins && ORIVON_BUILD=pic orivon-cc -shared plugin.c -o plugins/plugin.so && ORIVON_BUILD=pic orivon-cc host.c -o h.wasm && wasix-run --dir plugins h.wasm &&
  cmake -S cmake-app -B c-build -DCMAKE_TOOLCHAIN_FILE="$work/with a blank/$name/share/orivon.cmake" && cmake --build c-build && wasix-run c-build/app &&
  meson setup m-build meson-app --cross-file "$work/with a blank/$name/share/orivon.meson" && meson compile -C m-build && wasix-run m-build/app &&
  tar -xf dash.tar.gz && cd dash-0.5.12 && ORIVON_BUILD=fork orivon-configure && make -j2 && wasix-run src/dash -c 'echo "dash from a kit with a blank"') >> "$work/blank.log" 2>&1
for want in "caught" "in the parent" "the plugin says 42" "cmake, zlib" "meson, zlib" "dash from a kit with a blank"; do check "$work/blank.log" "$want" "path with a blank: $want"; done
[ $failed = 0 ] && echo "RESULT PASS" || echo "RESULT FAIL (logs in $work)"
exit $failed
