#!/bin/bash
# GAPS: wasm-ld resolves archives in any order and refuses GNU ld's --start-group and --end-group, which mean just that.
args=()
for a in "$@"; do case $a in -Wl,--start-group|-Wl,--end-group|-Wl,--warn-common) ;; *) args+=("$a") ;; esac; done
# wasixcc names libc before the objects, so its own main wrapper wins over a main in an archive, as BusyBox's is:
# the file that holds it is asked for first.
case " $* " in *" -c "*) ;; *" -o busybox_unstripped"*) args+=(-Wl,--undefined=bb_show_usage) ;; esac
exec wasixcc "${args[@]}"
