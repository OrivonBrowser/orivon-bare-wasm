# The ash of BusyBox 1.36.1: the shell and its built-in commands, no other applet (BusyBox as a whole is ../serve/busybox.sh).
. "$(dirname "$0")/../term/common.sh"
fetch b/busybox/busybox_1.36.1.orig.tar.bz2 b8cc24c9574d809e7279c3be349795c5d5ceb6fdf19ca709f80cde50e47de314
src=$OUT/src/busybox-1.36.1
build () {
  local dir=$OUT/ash-$KIND
  rm -rf "$dir"; mkdir -p "$dir"
  (cd "$dir"
   make -C "$src" O="$dir" defconfig > configure.log 2>&1
   grep -E '^(# )?CONFIG_(ASH|SH_|SHELL_|FEATURE_SH|FEATURE_EDITING|UNICODE|BASH_|FEATURE_BASH|LOCALE|LFS|LONG_OPTS|BUSYBOX\b)' .config | grep -v 'HUSH' > shell.config
   make -C "$src" O="$dir" allnoconfig >> configure.log 2>&1
   while read -r line; do
     name=${line#\# }; name=${name%%[= ]*}
     sed -i "/^$name=/d; /^# $name is not set/d" .config; echo "$line" >> .config
   done < shell.config
   yes '' | make oldconfig >> configure.log 2>&1
   local args=(SKIP_STRIP=y HOSTCC=cc)
   [ $KIND = linux ] || args+=(CC="$CC" AR="$AR")
   build_make "${args[@]}" > make.log 2>&1 || { echo "$KIND ash: not built ($dir/make.log)"; grep -m8 -E 'error:|undefined symbol|\*\*\*' make.log | cut -c1-200; exit 1; }
   cp busybox ash)
}
each build "$@"
