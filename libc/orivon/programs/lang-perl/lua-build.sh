# Run in the sandbox by lua.sh, in the folder it prepared, with CC set: compiles Lua and the two modules into ./lua.
set -e
# has <define> <headers> <expression>: the answer lukefile would get by compiling and linking.
# GAPS: the library's linux/netlink.h names few protocols, so the netlink constants are asked for by one of them.
has () { printf '#define _GNU_SOURCE\n%s\nint main(void) { %s; return 0; }\n' "$(for h in $2; do echo "#include <$h>"; done)" "$3" > obj/has.c; ! $CC obj/has.c -o obj/has.out $LIBS > /dev/null 2>&1 || echo " -D$1=1"; }
D="$(has HAVE_POSIX_FADVISE fcntl.h '(void)posix_fadvise(0,0,0,0)')$(has HAVE_SCHED_H sched.h '')$(has HAVE_SCHED_GETSCHEDULER sched.h '(void)sched_getscheduler(0)')"
D="$D$(has HAVE_SCHED_SETSCHEDULER sched.h '(void)sched_setscheduler(0,0,0)')$(has HAVE_SYS_MSG_H sys/msg.h '')$(has HAVE_MSGRCV sys/msg.h '(void)msgrcv(0,0,0,0,0)')$(has HAVE_MSGSND sys/msg.h '(void)msgsnd(0,0,0,0)')"
D="$D$(has HAVE_NET_IF_H 'sys/socket.h net/if.h' '')$(has HAVE_LINUX_NETLINK_H 'sys/socket.h linux/netlink.h' '(void)NETLINK_AUDIT')$(has HAVE_LINUX_IF_PACKET_H 'sys/socket.h linux/if_packet.h' '')"
D="$D$(has HAVE_STATVFS sys/statvfs.h 'struct statvfs s; (void)statvfs("/",&s)')$(has HAVE_TERMIOS_H termios.h '')$(has HAVE_TM_GMTOFF time.h 'struct tm t; t.tm_gmtoff=0')$(has HAVE_TM_ZONE time.h 'struct tm t; t.tm_zone=0')"
D="$D$(has HAVE_WS_XPIXEL 'sys/ioctl.h termios.h' 'struct winsize w; w.ws_xpixel=0')$(has HAVE_WS_YPIXEL 'sys/ioctl.h termios.h' 'struct winsize w; w.ws_ypixel=0')"
D="$D$(has HAVE_CRYPT 'unistd.h crypt.h' '(void)crypt("a","bc")')$(has HAVE_CRYPT_H crypt.h '')$(has HAVE_FDATASYNC unistd.h '(void)fdatasync(0)')$(has HAVE_DECL_FDATASYNC unistd.h '(void)fdatasync(0)')$(has HAVE_GETHOSTID unistd.h '(void)gethostid()')"
echo "$D" > defines
F="-O2 -w -DLUA_USE_POSIX -Ilua-src"
for c in lua-src/*.c; do n=${c##*/}; case $n in onelua.c|ltests.c|luac.c|lua.c) continue ;; esac; $CC $F -c $c -o obj/lua-${n%.c}.o; done
PRE=obj/preload.c
{ echo '#include "lua.h"'; echo '#include "lauxlib.h"'; echo '#include "lualib.h"'; } > $PRE
list=
mod () { # mod <module name>
  local f=luaopen_${1//./_}; echo "int $f(lua_State *L);" >> $PRE; list="$list { \"$1\", $f },"; }
mod socket.core; mod mime.core; mod socket.unix
for c in auxiliar buffer compat except inet io options select tcp timeout udp usocket luasocket mime unix unixstream unixdgram; do $CC $F -DLUASOCKET_DEBUG -Iluasocket/src -c luasocket/src/$c.c -o obj/so-$c.o; done
for c in luaposix/ext/posix/*.c luaposix/ext/posix/sys/*.c; do
  n=${c#luaposix/ext/posix/}; n=${n%.c}; [ $n = posix ] && continue
  $CC $F -DPACKAGE='"luaposix"' -DVERSION='"36.3"' -DNDEBUG -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 $D -Iluaposix/ext/include -c $c -o obj/px-${n//\//_}.o || { echo "luaposix $n does not compile" >&2; continue; }
  mod posix.${n//\//.}
done
# lyaml with libyaml in it, which luaposix's specs need.
if [ -d libyaml ]; then
  for c in libyaml/src/*.c; do n=${c##*/}; $CC $F -DYAML_VERSION_MAJOR=0 -DYAML_VERSION_MINOR=2 -DYAML_VERSION_PATCH=5 -DYAML_VERSION_STRING='"0.2.5"' -Ilibyaml/include -Ilibyaml/src -c $c -o obj/yaml-${n%.c}.o; done
  for c in lyaml/ext/yaml/*.c; do n=${c##*/}; $CC $F -DPACKAGE='"lyaml"' -DVERSION='"6.2.8"' -Ilibyaml/include -c $c -o obj/lyaml-${n%.c}.o; done
  mod yaml
fi
# LPeg, which specl's loader reads Lua with.
if [ -d lpeg ]; then
  for c in lpeg/*.c; do n=${c##*/}; $CC $F -c $c -o obj/lpeg-${n%.c}.o; done
  mod lpeg
fi
cat >> $PRE <<END
void orivon_openlibs(lua_State *L) {
  static const luaL_Reg own[] = { $list { 0, 0 } };
  const luaL_Reg *r;
  luaL_openlibs(L);
  luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);
  for (r = own; r->name; r++) { lua_pushcfunction(L, r->func); lua_setfield(L, -2, r->name); }
  lua_pop(L, 1);
}
END
$CC $F -c $PRE -o obj/preload.o
$CC $F -DluaL_openlibs=orivon_openlibs -c lua-src/lua.c -o obj/lua-main.o
# -O2 at the link too: without it wasm-opt leaves the frames of the build with fork large, and deep recursion ends early.
$CC -O2 obj/*.o -o lua -lm $LIBS
