#!/bin/bash
# Packages with C code from PyPI, built as wheels for the CPython that loads them (python.sh shared), then installed by pip
# on the host and tried by their own tests. python-wheel.sh build [name...] | test
# Needs python.sh linux and shared (or forkpic) run, and on this computer a python 3.13 of the same minor version for the build tools.
. "$(dirname "$0")/common.sh"
# WHEEL_KIND: python-shared (python.sh shared, the default) or python-forkpic (python.sh forkpic, C only).
KIND=${WHEEL_KIND:-python-shared}
EH=yes; [ "$KIND" = python-shared ] || EH=no
SHARED=$OUT/$KIND WHEELS=$OUT/wheels-$KIND VENV=$OUT/wheel-venv
PYPI=https://files.pythonhosted.org/packages
NAMES="markupsafe msgpack regex numpy"

source_of () { # source_of <name>: sets url and sum
  case $1 in
    markupsafe) url=$PYPI/38/9b/e422a865e1d5d57d0e509b4e0bf1c1a70a7f6382c29a5aa428df994c8bc8/markupsafe-3.0.4.tar.gz sum=2e9ad7dd851bf45fab9f75cbff4cb493fee9979e8d8c7c9c3ee119022518edd6 ;;
    msgpack) url=$PYPI/cc/52/1ec7ead2c7528bf3d1db73e886fa4df10f9e6f0eb7854a448b7090cfcef7/msgpack-1.2.4.tar.gz sum=475c44e12f2a5de766a8448783f149c9b33f3f49b88953c6cd739a77d93c732c ;;
    regex) url=$PYPI/d9/ba/c90ca0c8ab62bd547a9d200c2402c19147c2247f5deb4e21701474398be0/regex-2026.12.19.tar.gz sum=a37cc60c211acc3964e62acea22188636f90c6d4a017e0b1adf171219f7ae724 ;;
    numpy) url=$PYPI/4e/3a/8770c288c47f0b5c2a786d3c20e79f66fd245f2d42cd232d7cd5e00e83e5/numpy-2.5.5.tar.gz sum=5cddc243c75114ba845f01b1f87aca1572dbf7b6c2d88636ed3e1d2bccd7f1bf ;;
    *) echo "unknown package $1" >&2; return 1 ;;
  esac
}

venv () {
  [ -x "$VENV/bin/ninja" ] && return 0
  python3 -m venv "$VENV" && "$VENV/bin/pip" install -q setuptools wheel cython meson meson-python ninja && chmod -R a+rX "$VENV"
}

# The build's python reads the target's sysconfig, so setuptools and meson see the compiler and the suffixes of the target.
target_env () {
  wasm_env_file
  local data; data=$(cd "$SHARED" && ls -d build/lib.*) || return 1
  # sysconfig names the headers under the prefix, which here is this computer's own python's: the target's come first.
  local inc=$SHARED/root/usr/local/include/python3.13
  cat > "$OUT/meson-cross.ini" <<END
[binaries]
c = ['wasixcc', '-I$inc']
cpp = ['wasix++', '-I$inc']
ar = 'llvm-ar'
ranlib = 'llvm-ranlib'
[host_machine]
system = 'linux'
cpu_family = 'wasm32'
cpu = 'wasm32'
endian = 'little'
[properties]
needs_exe_wrapper = true
longdouble_format = 'IEEE_QUAD_LE'
END
  cat > "$OUT/wheel-env.sh" <<END
. '$OUT/wasm-env.sh'
export WASIXCC_PIC=yes WASIXCC_WASM_EXCEPTIONS=$EH WASIXCC_RUN_WASM_OPT=yes
export PATH="$VENV/bin:\$PATH" _PYTHON_HOST_PLATFORM=linux-wasm32 PYTHONPATH="$SHARED/$data"
export _PYTHON_SYSCONFIGDATA_NAME=\$(basename "$SHARED/$data"/_sysconfigdata_*.py .py)
export CC="wasixcc -I$inc" CXX="wasix++ -I$inc" LDSHARED="wasixcc -shared" LDCXXSHARED="wasix++ -shared" CPPFLAGS= LDFLAGS=
END
}

build () {
  venv; target_env; mkdir -p "$WHEELS" "$OUT/wheel-build"
  local name url sum dir extra
  for name in ${@:-$NAMES}; do
    source_of "$name"; fetch "$url" "$sum"
    dir=$OUT/wheel-build/$KIND-$name; rm -rf "$dir"; mkdir -p "$dir"; cp "$OUT/dl/${url##*/}" "$dir/"
    [ "$(id -u)" != 0 ] || chown -R orv "$dir" "$WHEELS"
    extra=
    [ "$name" != numpy ] || extra="-Csetup-args=--cross-file=$OUT/meson-cross.ini -Csetup-args=-Dallow-noblas=true -Ccompile-args=-j$JOBS"
    sandbox "$dir" sh -c ". '$OUT/wheel-env.sh' && python -m pip wheel -v --no-build-isolation --no-deps --no-cache-dir -w '$WHEELS' $extra ./${url##*/}" > "$dir/build.log" 2>&1 &&
      echo "$name: $(ls "$WHEELS" | grep -i "^$name" )" || { echo "$name: not built ($dir/build.log)"; grep -m5 -E 'error:|ERROR' "$dir/build.log" | cut -c1-200; }
  done
}

# Pure wheels the tests are run by.
TOOLS="51/39/1f5d8c8877a0fa327db959c19341d4be61660de1ab6b7391f9eb805bcd67/pytest-9.2.0-py3-none-any.whl:07acdcf88ec174f907dc01af70bf52d49b014bbab03faeeade31c96b18c2e588
56/43/4ca9e49d27a1fcf6bece6f6aec0ea46bb9112489b93d4b688fb415457bdb/iniconfig-2.3.1-py3-none-any.whl:9121e2c1fdb355232495be3194c8dfe87ccc2d5dee45947b78e68f499790d7a7
40/9e/2b38731e0fc536806f16490e1a12d7f0dc2a1235aa8cc07bcc75416a7daa/pluggy-1.7.0-py3-none-any.whl:7dd7b0d8832ba3cb632c306926ded123429211b83641b35dc5c41ad2d34f9bec
ba/7b/5504f91c9c2733f693d7759e50ede5d27119d4da7e5836c46d3b5ff81d56/packaging-26.4-py3-none-any.whl:81383611a09c1bc0b08b76e0fd5829d7c6824c65b27a6aee339da133f4233ea2
1e/69/7571ad1e4f4bc84a53d917d18e4cf0b75c2c71b2ee5baeb44637a91c47f6/pygments-2.21.1-py3-none-any.whl:25abec17e464ad42ce80606a0f2f9d9097c59868e168ec41f28620c1d74f15e6
52/01/02849c14b948fdc5b7a6959c1f22ebeebc4002fd0f0db02f4a216353c114/hypothesis-6.140.0-py3-none-any.whl:ff251c41e4ffed6484720ffef68b31f705e62f50e22947f9f7ef1206b715f376
32/46/9cb0e58b2deb7f82b84065f37f3bffeb12413f947f9388e4cac22c4621ce/sortedcontainers-2.4.0-py2.py3-none-any.whl:a163dcaede0f1c021485e957a39245190e74249897e2ae4b2aa38595db237ee0
64/b4/17d4b0b2a2dc85a6df63d1157e028ed19f90d4cd97c36717afef2bc2f395/attrs-26.1.0-py3-none-any.whl:c647aa4a12dfbad9333ca4e71fe62ddc36f4e63b2d260a37a8b83d2f043ac309"

host () { # host <root> <argument of python...>
  local root=$1; shift
  # ORIVON_CALL_CASTS: an extension that casts its functions, as regex does, needs it.
  timeout -k 5 "${LIMIT:-2800}" node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$root" --env HOME=/tmp --env LANG=C.UTF-8 --env "ORIVON_CALL_CASTS=${CASTS:-0}" --cwd /tmp \
    --argv0 /usr/local/bin/python3.13 "$root/usr/local/bin/python3.13" "$@" < /dev/null
}

# The wheels, laid into a copy of the build's root, then each package's own tests on the host.
check () {
  : "${SHIM:?SHIM names a checkout of orivon-shim}"
  local root=$OUT/wheel-root entry file name site
  rm -rf "$root"; cp -a "$SHARED/root" "$root"; rm -rf "$root/tmp"; mkdir -p "$root/tmp" "$root/pkgtests"
  site=$root/usr/local/lib/python3.13/site-packages
  for entry in $TOOLS; do
    file=$OUT/dl/$(basename "${entry%:*}")
    [ -f "$file" ] || curl -sSfL --max-time 600 -o "$file" "$PYPI/${entry%:*}"
    echo "${entry##*:}  $file" | sha256sum -c - > /dev/null || return 1
    python3 -I -m zipfile -e "$file" "$site/"
  done
  for file in "$WHEELS"/*.whl; do python3 -I -m zipfile -e "$file" "$site/"; done
  # pytest imports subprocess, which a build with no fork does not have.
  printf 'def fork_exec(*args):\n    raise OSError(38, "no fork in this build")\n' > "$site/_posixsubprocess.py"
  for name in markupsafe msgpack; do
    source_of "$name"; fetch "$url" "$sum"
    local tests; tests=$(ls -d "$OUT/src/$name"-*/test* | head -1)
    cp -r "$tests" "$root/pkgtests/t_$name"; rm -f "$root/pkgtests/t_$name/__init__.py"
  done
  host "$root" -m pytest -q -p no:cacheprovider -W ignore --rootdir /pkgtests /pkgtests/t_markupsafe /pkgtests/t_msgpack
  CASTS=1 host "$root" -m pytest -q -p no:cacheprovider -W ignore --rootdir /pkgtests /usr/local/lib/python3.13/site-packages/regex/tests -k "not test_main"
  host "$root" -m pytest -q -p no:cacheprovider -W ignore --pyargs numpy.linalg numpy.fft numpy.polynomial
  host "$root" -m pytest -q -p no:cacheprovider -W ignore --pyargs numpy.random numpy.lib numpy.ma
  CASTS=1 host "$root" -m pytest -q -p no:cacheprovider -W ignore --pyargs numpy._core
}

step=${1:?python-wheel.sh build}; shift
case $step in build) set +e; build "$@" ;; test) set +e; check ;; *) exit 64 ;; esac
