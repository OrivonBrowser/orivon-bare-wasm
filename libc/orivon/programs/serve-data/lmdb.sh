#!/bin/bash
# LMDB 0.9.33 and its test programs: shared maps, its lock file and locks between processes.
. "$(dirname "$0")/common.sh"
tar_it () { get https://codeload.github.com/LMDB/lmdb/tar.gz/refs/tags/LMDB_0.9.33 9c352fa9bdad53d920128ac6a62296f2850c7e29862a610d3a72f5f49a1cd7ea lmdb.tgz; }
TARGETS="mtest mtest2 mtest3 mtest4 mtest5 mdb_stat mdb_copy mdb_dump mdb_load"
linux () { tar_it; src lmdb.tgz "$OUT/lmdb-linux"; native "$OUT/lmdb-linux" "make -C libraries/liblmdb -j$JOBS $TARGETS > make.log 2>&1" || first_errors "$OUT/lmdb-linux/make.log"; }
wasm () {
  tar_it; src lmdb.tgz "$OUT/lmdb-wasm"; wasm_env_file
  in_wasm "$OUT/lmdb-wasm" "$MAKE_WASM -C libraries/liblmdb $TARGETS CC=\"\$CC\" AR=\"\$AR\" > make.log 2>&1" || first_errors "$OUT/lmdb-wasm/make.log"
}
# Each program fills testdb, then its tools read it back and copy it.
script () {
  cat <<'END'
r=$1; shift; cd libraries/liblmdb
for t in mtest mtest2 mtest3 mtest4 mtest5; do
  rm -rf testdb copy loaded; mkdir testdb copy loaded
  $r ./$t > $t.log 2>&1; s=$?; [ $s = 0 ] && echo "PASS $t" || echo "FAIL $t $s $(tail -1 $t.log | cut -c1-150)"
  $r ./mdb_stat -a testdb > stat.log 2>&1; s=$?; [ $s = 0 ] && echo "PASS $t-stat $(grep -c 'Entries' stat.log)" || echo "FAIL $t-stat $s $(tail -1 stat.log)"
  $r ./mdb_copy testdb copy > copy.log 2>&1; s=$?; [ $s = 0 ] && echo "PASS $t-copy" || echo "FAIL $t-copy $s $(tail -1 copy.log)"
  $r ./mdb_dump -a testdb > dump.log 2>&1 && $r ./mdb_load -f dump.log loaded > load.log 2>&1; s=$?; [ $s = 0 ] && echo "PASS $t-dump-load" || echo "FAIL $t-dump-load $s $(tail -1 load.log)"
done
END
}
test_linux () { script > "$OUT/lmdb-linux/run.sh"; sandbox "$OUT/lmdb-linux" timeout -k 5 600 sh run.sh "" | tee "$OUT/lmdb-linux.results"; }
test_host () {
  script > "$OUT/lmdb-wasm/run.sh"
  cat > "$OUT/lmdb-wasm/host" <<END
#!/bin/sh
PATH=$NODE_DIR:\$PATH HOSTRUN_ROOT=$OUT/lmdb-wasm SHIM=$SHIM exec $DATA/../lang2/hostrun "\$@"
END
  chmod +x "$OUT/lmdb-wasm/host"
  sandbox "$OUT/lmdb-wasm" timeout -k 5 900 sh run.sh "$OUT/lmdb-wasm/host" | tee "$OUT/lmdb-host.results"
}
steps "$@"
