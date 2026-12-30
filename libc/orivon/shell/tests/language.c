// The shell's language, as scripts that configure and build use it: judged by this computer's /bin/sh.
// covers: f:chdir
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static const char *scripts[] = {
	"a='x y z'; set -- $a; echo $# $2; IFS=:; b=p:q; set -- $b; echo $1-$2",
	"x=abc.tar.gz; echo ${x%.*} ${x%%.*} ${x#*.} ${x##*.} ${#x}",
	"unset u; echo ${u-def} ${u:=set} $u; e=; echo \"[${e:-empty}][${e-kept}]\"",
	"f() { local v=in; echo $v $1; return 3; }; v=out; f a; echo $? $v",
	"case foo.c in *.h) echo h;; *.c|*.cc) echo c;; esac",
	"i=0; while [ $i -lt 3 ]; do i=$((i+1)); done; until [ $i -eq 0 ]; do i=$((i-1)); done; echo $i",
	"printf 'one\\ntwo words\\n' | while read a b; do echo \"$a/$b\"; done",
	"trap 'echo bye' EXIT; echo hi",
	"trap 'echo got' USR1; kill -USR1 $$; echo after",
	"(cd /; pwd); echo $(( (5+3)*2 % 7 )) $((1<<4))",
	"sleep 0.1 & wait $!; echo waited $?; true | false; echo $?",
	"set -e; false; echo not",
	"set -u; echo ${nope} 2>/dev/null; echo not",
	"exec 3>f; echo via3 >&3; exec 3>&-; read l <f; echo $l; rm f",
	"cat <<-X | sed s/a/b/\n\tindented a\n\tX",
	"echo 'a b' | (read x y; echo $y $x)",
	"set -f; echo /*; set +f",
	"eval 'z=1; echo $z'; . /dev/null; echo ok",
	"command -v sh >/dev/null && echo found; type cd | head -n 1",
	"getopts ab: o -a -b val; echo $o; getopts ab: o -a -b val; echo $o $OPTARG",
	"yes | head -n 2; seq 100000 | head -n 1",
	"test -d /tmp -a ! -f /tmp && echo dir; [ abc != abd ] && echo ne",
	"v=$(printf 'x\\n\\n\\n'); echo \"<$v>\"",
	"echo ~root >/dev/null && echo tilde; umask 022; umask",
};

int main(void)
{
	if (chdir("/tmp")) return 1;
	for (size_t i = 0; i < sizeof scripts / sizeof *scripts; i++) {
		printf("== %zu\n", i);
		fflush(stdout);
		int s = system(scripts[i]);
		printf("-- %d\n", s >> 8);
	}
	return 0;
}
