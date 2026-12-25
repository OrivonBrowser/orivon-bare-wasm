#!/bin/bash
# PostgreSQL 17 with its real loadable modules (plpgsql, the contrib extensions, libpq), in the build with both shared
# libraries and fork. No source file is changed. Needs bison and flex.
#
#   bash libc/orivon/programs/serve/postgres.sh [fetch] [host] [test-host]
#
# test-host runs the regression tests of PostgreSQL but those that recurse thousands of calls deep (infinite_recurse,
# json, jsonb), which the engine's call stack ends before PostgreSQL's own check of its stack does.
. "$(dirname "$0")/lib.sh"
NAME=postgres KIND=forkpic
URL=https://codeload.github.com/postgres/postgres/tar.gz/REL_17_2
SUM=dea967b2c9fd112c27478354e3fcf8d5a5f00acc7cc6d8d185c3fae70b6eb67a
ROOTFS=$CACHE/$NAME/rootfs

host () {
  unpack host || return 1
  ( wasm_env; cd "$CACHE/$NAME/host" || exit 1
    [ -f config.status ] || ./configure --build="$(uname -m)-pc-linux-gnu" --host=wasm32-unknown-linux-gnu CC="$CC" AR=wasixar RANLIB=wasixranlib \
      CFLAGS=-O2 --prefix=/pg --with-system-tzdata=/usr/share/zoneinfo --without-readline --without-zlib --without-icu || exit 1
    make -j"$JOBS" && make -j"$JOBS" -C src/test/regress && make install DESTDIR="$ROOTFS" && make -C contrib install DESTDIR="$ROOTFS" )
}

test-host () {
  local t=$CACHE/$NAME/host/src/test/regress
  rm -rf "$ROOTFS/tmp" "$ROOTFS/regress"; mkdir -p "$ROOTFS/tmp" "$ROOTFS/regress" "$ROOTFS/usr/share"
  cp -rL /usr/share/zoneinfo "$ROOTFS/usr/share/" 2> /dev/null
  cp -r "$t/sql" "$t/expected" "$t/data" "$t/parallel_schedule" "$t/resultmap" "$t"/*.so "$ROOTFS/regress/"
  cp "$t/pg_regress" "$ROOTFS/pg/bin/"
  sed -i -E '/^test:/ s/ (infinite_recurse|json|jsonb)\b//g' "$ROOTFS/regress/parallel_schedule"
  zcat "$SHIM/src/shim/wasix/programs/dash.wasm.gz" > "$ROOTFS/sh.wasm"
  cat > "$ROOTFS/regress.sh" <<'RUN'
export PATH=/pg/bin:/bin PGHOST=/tmp PGUSER=postgres TZ=PST8PDT PGDATESTYLE='Postgres, MDY'
initdb -D /tmp/data -U postgres --no-sync || exit 1
pg_ctl -D /tmp/data -l /tmp/server.log -o "-k /tmp -c listen_addresses=''" -w start || exit 1
mkdir -p /tmp/out; cd /regress
pg_regress --inputdir=/regress --outputdir=/tmp/out --bindir=/pg/bin --dlpath=/regress --max-concurrent-tests=20 --schedule=/regress/parallel_schedule
pg_ctl -D /tmp/data -m fast -w stop
RUN
  wasm 1800 "$ROOTFS" --cwd /tmp --env PATH=/pg/bin:/bin "$ROOTFS/sh.wasm" /regress.sh
}

for step in "${@:-fetch}"; do "$step" || exit 1; done
