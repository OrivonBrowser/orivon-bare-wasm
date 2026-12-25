#!/bin/bash
# PostgreSQL 17 with fork and shared memory, and its own `make check`. Run as a serve recipe (../serve/lib.sh):
#   bash libc/orivon/programs/shared/postgresql.sh [fetch] [linux] [host] [test-linux] [test-host]
# No source file of PostgreSQL is changed. The build with fork loads no libraries, so the modules a server loads are
# linked into postgres and dlopen is answered from a table (modules.py).
# GAPS: -fPIC is refused by the fork build (wcc-nopic drops it).
NAME=postgresql
KIND=fork
URL=https://codeload.github.com/postgres/postgres/tar.gz/refs/tags/REL_17_2
SUM=dea967b2c9fd112c27478354e3fcf8d5a5f00acc7cc6d8d185c3fae70b6eb67a
SHARED=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
# shellcheck source=../serve/lib.sh
. "$SHARED/../serve/lib.sh"
OPTIONS="--without-readline --without-zlib --without-icu --with-system-tzdata=/usr/share/zoneinfo --prefix=/pg"
BASE=$CACHE/$NAME; R=$BASE/root; H=$BASE/host

linux () {
  # shellcheck disable=SC2086
  auto_linux $OPTIONS CFLAGS=-O2 && make -C "$BASE/linux" DESTDIR="$BASE/linux-inst" install &&
    make -k -C "$BASE/linux/contrib" -j "$JOBS" install DESTDIR="$BASE/linux-inst"
}

configure_step () { "$@"; }
mk () { make -C "$H/$1" -j "$JOBS" "${@:2}"; }
# module <name> <folder> <object>...: compiles a module's objects and remembers them for the table.
module () {
  local name=$1 dir=$2 object list=; shift 2
  for object in "$@"; do
    mk "$dir" "$object" CFLAGS="-O2 -DPg_magic_func=${name}_Pg_magic_func -D_PG_init=${name}__PG_init" || return 1
    list="$list${list:+,}$H/$dir/$object"
  done
  echo "$name=$list" >> "$BASE/modules"
}
modules () {
  local dir name object
  : > "$BASE/modules"
  module plpgsql src/pl/plpgsql/src pl_comp.o pl_exec.o pl_funcs.o pl_gram.o pl_handler.o pl_scanner.o || return 1
  module dict_snowball src/backend/snowball dict_snowball.o || return 1
  for dir in "$H"/src/backend/utils/mb/conversion_procs/*/; do
    dir=${dir#"$H"/}; dir=${dir%/}
    name=$(awk '$1=="NAME"{print $3}' "$H/$dir/Makefile")
    module "$name" "$dir" $(cd "$H/$dir" && ls ./*.c | sed 's,^\./,,; s/c$/o/') || return 1
  done
  module libpqwalreceiver src/backend/replication/libpqwalreceiver libpqwalreceiver.o || return 1
  module regress src/test/regress regress.o || return 1
  module refint contrib/spi refint.o || return 1
  module autoinc contrib/spi autoinc.o || return 1
  contrib_modules
}
# Every module of contrib/ that needs no library this build has none of.
contrib_dirs () {
  local dir
  for dir in "$H"/contrib/*/; do
    dir=${dir%/}
    case ${dir##*/} in spi|start-scripts|*_plperl|*_plpython|bool_plperl|sepgsql|sslinfo|uuid-ossp|xml2|pgcrypto) continue ;; esac
    [ -f "$dir/Makefile" ] && echo "${dir##*/}"
  done
}
variable () { make -s --no-print-directory -C "$H/contrib/$1" --eval='show: ; @echo $($(V))' V="$2" show 2>/dev/null; }
contrib_modules () {
  local name big one objects
  for name in $(contrib_dirs); do
    big=$(variable "$name" MODULE_big)
    if [ -n "$big" ]; then
      objects=$(variable "$name" OBJS | tr ' ' '\n' | grep '\.o$' | tr '\n' ' ')
      module "$big" "contrib/$name" $objects || return 1
    else
      for one in $(variable "$name" MODULES); do module "$one" "contrib/$name" "$one.o" || return 1; done
    fi
  done
}

host () {
  local object extra= stemmers=$H/src/backend/snowball/libstemmer
  unpack host && wasm_env && export CC=$SHARED/wcc-nopic AR=llvm-ar || return 1
  cd "$H" || return 1
  # shellcheck disable=SC2086
  [ -f src/include/pg_config.h ] || ./configure --host=wasm32-wasi --with-template=linux $OPTIONS CFLAGS=-O2 || return 1
  mk src/backend generated-headers && mk src/port && mk src/common && mk src/fe_utils || return 1
  modules || return 1
  for object in $(cd "$stemmers" && ls stem_*.c api.c utilities.c | sed 's/c$/o/'); do
    mk src/backend/snowball "libstemmer/$object" || return 1
    extra="$extra $stemmers/$object"
  done
  python3 -I "$SHARED/modules.py" "$BASE/table.c" "$BW_TOOLS/llvm/bin/llvm-nm" $(cat "$BASE/modules") || return 1
  wasixcc -O2 -c "$BASE/table.c" -o "$BASE/table.o" || return 1
  # Two copies of libpq, because a static program cannot hide one set of encoding functions behind another: the server
  # and initdb name them privately, as libpgcommon does, psql and pg_ctl by their public names, from libpgcommon_shlib.
  make -C src/interfaces/libpq clean && mk src/interfaces/libpq libpq.a COPT='-DUSE_PRIVATE_ENCODING_FUNCS -Dpg_link_canary_is_frontend=libpq_link_canary' && cp src/interfaces/libpq/libpq.a "$BASE/libpq-server.a" || return 1
  mk src/bin/initdb initdb -o submake-libpq -o submake-libpgport -o submake-libpgfeutils || return 1
  make -C src/interfaces/libpq clean && mk src/interfaces/libpq libpq.a || return 1
  local bin
  for bin in pg_ctl psql; do
    mk src/bin/$bin $bin -o submake-libpq -o submake-libpgport -o submake-libpgfeutils LDFLAGS_EX=../../common/libpgcommon_shlib.a || return 1
  done
  touch src/backend/main/main.c
  mk src/backend postgres "LDFLAGS_EX=$BASE/table.o $(cut -d= -f2 "$BASE/modules" | tr ',\n' '  ') $extra $BASE/libpq-server.a \
    -Wl,--wrap=dlopen -Wl,--wrap=dlsym -Wl,--wrap=dlclose -Wl,--wrap=dlerror" || return 1
  touch src/test/regress/pg_regress.c
  mk src/test/regress pg_regress -o submake-libpgport LDFLAGS_EX=../../common/libpgcommon_shlib.a || return 1
  touch src/test/isolation/isolationtester.c
  mk src/test/isolation isolationtester pg_isolation_regress -o submake-libpq -o submake-libpgport -o submake-libpgfeutils LDFLAGS_EX=../../common/libpgcommon_shlib.a || return 1
  install_root
}

# The folder the host sees as "/". `make install` would build the shared libraries this build has none of, so the data
# files come from the Linux build's install and the programs are copied by name.
install_root () {
  local name
  rm -rf "$R"; mkdir -p "$R/pg/bin" "$R/pg/lib/postgresql" "$R/regress" "$R/tmp" "$R/usr/share"
  cp -r "$BASE/linux-inst/pg/share" "$R/pg/share" && cp -r /usr/share/zoneinfo "$R/usr/share/zoneinfo" || return 1
  cp "$H"/src/backend/postgres "$H"/src/bin/{initdb/initdb,pg_ctl/pg_ctl,psql/psql} "$H"/src/test/regress/pg_regress "$R/pg/bin/" || return 1
  cp -r "$H"/src/test/regress/{sql,expected,data,parallel_schedule} "$R/regress/"
  mkdir -p "$R/isolation" && cp -r "$H"/src/test/isolation/{specs,expected,isolation_schedule} "$R/isolation/"
  cp "$H"/src/test/isolation/{isolationtester,pg_isolation_regress} "$R/pg/bin/" || return 1
  for name in $(cut -d= -f1 "$BASE/modules"); do echo "linked into postgres" > "$R/pg/lib/postgresql/$name.so"; done
  for name in regress refint autoinc; do cp "$R/pg/lib/postgresql/$name.so" "$R/regress/"; done
}

test_linux () { cd "$BASE/linux" && make check; }
test_host () {
  mkdir -p "$BASE/tmp" && export TMPDIR=$BASE/tmp
  gunzip -c "$SHIM/src/shim/wasix/programs/dash.wasm.gz" > "$BASE/sh.wasm"; cp "$BASE/sh.wasm" "$R/sh.wasm"
  cat > "$R/check.sh" <<'SH'
cd /regress
pg_regress --temp-instance=/tmp/check --bindir=/pg/bin --inputdir=/regress --outputdir=/tmp/out --expecteddir=/regress --dlpath=/regress --port=47814 --max-concurrent-tests=20 --schedule=/regress/parallel_schedule
echo "pg_regress: exit $?"
SH
  wasm "${LIMIT:-3000}" "$R" --cwd /tmp --env PATH=/pg/bin:/bin "$R/sh.wasm" /check.sh
}

# The isolation tests: several sessions at once, each step in a set order.
isolation_linux () { cd "$BASE/linux" && make -C src/test/isolation check; }
isolation_host () {
  mkdir -p "$BASE/tmp" && export TMPDIR=$BASE/tmp
  gunzip -c "$SHIM/src/shim/wasix/programs/dash.wasm.gz" > "$R/sh.wasm"
  cat > "$R/isolation.sh" <<'SH'
cd /isolation
pg_isolation_regress --temp-instance=/tmp/check --bindir=/pg/bin --inputdir=/isolation --outputdir=/tmp/iso --expecteddir=/isolation --port=47815 --schedule=/isolation/isolation_schedule
echo "pg_isolation_regress: exit $?"
SH
  wasm "${LIMIT:-3000}" "$R" --cwd /tmp --env PATH=/pg/bin:/bin "$R/sh.wasm" /isolation.sh
}

# Each contrib module's own tests, on a server of their own as its `make check` has it.
contrib_linux () {
  local name
  for name in $(H=$BASE/linux contrib_dirs); do
    [ -n "$(H=$BASE/linux variable "$name" REGRESS)" ] || continue
    make -C "$BASE/linux/contrib/$name" check > "$BASE/log/contrib-$name-linux.log" 2>&1; echo "$name $?"
  done
}
contrib_host () {
  local name tests opts
  mkdir -p "$BASE/tmp" && export TMPDIR=$BASE/tmp
  gunzip -c "$SHIM/src/shim/wasix/programs/dash.wasm.gz" > "$R/sh.wasm"
  for name in $(contrib_dirs); do
    tests=$(variable "$name" REGRESS)
    [ -n "$tests" ] || continue
    # Its own --dlpath names the build tree; the modules' regress functions are answered from /regress here.
    opts=$(variable "$name" REGRESS_OPTS | sed 's|--dlpath=[^ ]*||')
    mkdir -p "$R/contrib/$name" && cp -r "$H/contrib/$name"/{sql,expected} "$R/contrib/$name/"
    cp "$H/contrib/$name"/*.conf "$H/contrib/$name"/{data,*.data} "$R/contrib/$name/" 2>/dev/null
    cp -r "$H/contrib/$name/data" "$R/contrib/$name/" 2>/dev/null
    printf 'cd /contrib/%s\npg_regress --temp-instance=/tmp/c-%s --bindir=/pg/bin --inputdir=. --outputdir=/tmp/o-%s --expecteddir=. --dlpath=/regress --port=47816 %s %s\necho "exit $?"\n' \
      "$name" "$name" "$name" "$opts" "$tests" > "$R/contrib.sh"
    wasm "${LIMIT:-300}" "$R" --cwd /tmp --env PATH=/pg/bin:/bin "$R/sh.wasm" /contrib.sh > "$BASE/log/contrib-$name-host.log" 2>&1
    echo "$name $(grep -E '^# (All|[0-9]+ of)|^exit ' "$BASE/log/contrib-$name-host.log" | tr '\n' ' ')"
  done
}

recipe "$@"
