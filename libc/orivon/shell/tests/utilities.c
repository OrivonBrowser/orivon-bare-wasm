// The utilities scripts lean on, with the options they pass: judged by this computer's own.
// env: LC_ALL=C
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *scripts[] = {
	"printf 'b\\na\\nc\\na\\n' >f; sort f; sort -u -r f; sort f | uniq -c | sed 's/^ *//'",
	"printf '10\\n9\\n100\\n' | sort -n | tail -n 1; printf 'x:2\\ny:1\\n' | sort -t: -k2 | cut -d: -f1",
	"printf 'alpha\\nbeta\\ngamma\\n' >f; grep -n 'a$' f; grep -c et f; grep -v -e alpha -e beta f; grep -q zz f || echo no",
	"sed -n '2p' f; sed -e 's/\\(a\\)/[\\1]/g' -e '/beta/d' f; sed -i s/gamma/delta/ f; cat f",
	"awk '{ n += length($0) } END { print n, NR }' f; echo a:b | awk -F: '{ printf \"%s-%s\\n\", $2, $1 }'",
	"mkdir -p d/e/f; touch d/e/f/g d/h.c; find d -name '*.c'; find d -type f | sort; find d -type f -exec basename {} \\; | sort",
	"ls d; ls -a d/e; ls -1 d/e/f",
	"cp -r d d2; mv d2 d3; ls d3; rm -rf d d3; test -e d || echo removed",
	"echo hello >a; ln a b; ln -s a c; cat c; readlink c; chmod 600 a; stat -c '%a %h %s' a; rm a b c",
	"printf 'one two\\nthree\\n' | wc -l -w -c | tr -s ' ' | sed 's/^ //'",
	"echo abc | tr a-y b-z; echo 'a  b' | tr -s ' '; echo abc123 | tr -d '[:digit:]'",
	"basename /x/y.sh .sh; dirname /x/y/z; expr 3 + 4; expr abc : 'a\\(.\\)'; seq -s, 1 4",
	"printf '1\\n2\\n3\\n' | xargs echo; printf 'a b' | xargs -n1 printf '<%s>'; echo",
	"echo data >x; tar -cf t.tar x; rm x; tar -xf t.tar; cat x; gzip -c x | gunzip; rm x t.tar",
	"echo same >p; echo same >q; cmp p q && echo equal; echo other >q; diff -u p q | grep '^[-+][so]'; comm -12 p p",
	"printf 'abc' | od -An -c | tr -s ' '; printf 'abc' | md5sum | cut -c1-32; printf abc | base64; printf abc | sha256sum | cut -c1-16",
	"d=$(mktemp -d); test -d \"$d\" && echo made; rmdir \"$d\"; t=$(mktemp); test -f \"$t\" && rm \"$t\" && echo file",
	"id -u; id -un >/dev/null && echo named; uname -s; env -i A=1 B=2 env; date -u -d @0 +%Y-%m-%d",
	"printf 'a\\tb\\n' | expand -t4; printf 'x\\n' | nl | tr -s ' \\t' ' '; printf '1\\n2\\n' | paste -s -d+",
	"printf '%5.1f|%-4s|%04d\\n' 3.14159 ab 7; which sh >/dev/null && echo which",
};

int main(void)
{
	if (chdir("/tmp")) return 1;
	mkdir("/tmp/utilities-t", 0755);
	if (chdir("/tmp/utilities-t")) return 1;
	for (size_t i = 0; i < sizeof scripts / sizeof *scripts; i++) {
		printf("== %zu\n", i);
		fflush(stdout);
		int s = system(scripts[i]);
		printf("-- %d\n", s >> 8);
	}
	system("rm -f f p q; cd /tmp && rmdir utilities-t");
	return 0;
}
