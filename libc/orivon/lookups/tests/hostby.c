// covers: f:gethostbyname f:gethostbyname2 f:gethostbyname_r f:gethostbyname2_r f:gethostbyaddr f:gethostbyaddr_r f:hstrerror f:herror f:sethostent f:endhostent
// Numeric names and localhost through the older calls, their _r forms with every buffer size up to the first that serves, and errors.
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void he(const char *what, struct hostent *h) {
	if (!h) { printf("%s: none %d\n", what, h_errno); return; }
	char b[INET6_ADDRSTRLEN];
	printf("%s: %s type %d len %d first %s null-ended %d\n", what, h->h_name, h->h_addrtype == AF_INET ? 4 : 6, h->h_length,
		inet_ntop(h->h_addrtype, h->h_addr_list[0], b, sizeof b), h->h_aliases != 0);
}
static void *many(void *arg) {
	long bad = 0, me = (long)arg;
	for (int i = 0; i < 100; i++) {
		struct hostent h, *r = 0;
		char b[1024], name[32];
		int err = 0;
		snprintf(name, sizeof name, "10.%ld.%d.9", me, i);
		int e = gethostbyname_r(i & 1 ? "localhost" : name, &h, b, sizeof b, &r, &err);
		char got[64] = "";
		if (r) inet_ntop(AF_INET, r->h_addr_list[0], got, sizeof got);
		bad += e || !r || strcmp(got, i & 1 ? "127.0.0.1" : name);
	}
	return (void *)bad;
}
int main(void) {
	he("v4", gethostbyname("93.184.216.34"));
	he("short v4", gethostbyname("127.1"));
	he("localhost", gethostbyname("localhost"));
	he("2 v4", gethostbyname2("1.2.3.4", AF_INET));
	he("2 v6", gethostbyname2("2001:db8::1", AF_INET6));
	he("invalid", gethostbyname("nothing.invalid"));
	/* Which h_errno an impossible question gets is each library's own. */
	printf("empty none %d\n", !gethostbyname(""));
	struct in_addr a;
	inet_pton(AF_INET, "127.0.0.1", &a);
	he("addr loop", gethostbyaddr(&a, 4, AF_INET));
	inet_pton(AF_INET, "192.0.2.7", &a);
	he("addr unknown", gethostbyaddr(&a, 4, AF_INET));
	printf("addr bad len none %d\n", !gethostbyaddr(&a, 3, AF_INET));
	printf("addr bad family none %d\n", !gethostbyaddr(&a, 4, AF_UNIX));

	const char *names[] = {"1.2.3.4", "localhost"};
	for (int k = 0; k < 2; k++) {
		int size = 0, odd = 0;
		struct hostent h, *r;
		char b[2048];
		int err;
		for (; size <= 2048; size++) {
			r = (void *)1; err = 0;
			int e = gethostbyname_r(names[k], &h, b, size, &r, &err);
			if (!e && r == &h) break;
			if (e != ERANGE || r) odd++;
		}
		printf("byname_r %s serves %d odd %d\n", names[k], size <= 2048, odd);
		for (size = 0, odd = 0; size <= 2048; size++) {
			r = (void *)1; err = 0;
			int e = gethostbyname2_r(names[k], AF_INET, &h, b, size, &r, &err);
			if (!e && r == &h) break;
			if (e != ERANGE || r) odd++;
		}
		printf("byname2_r %s serves %d odd %d\n", names[k], size <= 2048, odd);
	}
	{
		struct hostent h, *r = (void *)1;
		char b[1024];
		int err = 0;
		int e = gethostbyname_r("nothing.invalid", &h, b, sizeof b, &r, &err);
		printf("byname_r invalid %d %d %d\n", e != 0, !r, err == HOST_NOT_FOUND);
		inet_pton(AF_INET, "127.0.0.1", &a);
		r = (void *)1;
		e = gethostbyaddr_r(&a, 4, AF_INET, &h, b, sizeof b, &r, &err);
		printf("byaddr_r %d %s\n", e, r ? r->h_name : "none");
		e = gethostbyaddr_r(&a, 4, AF_INET, &h, b, 3, &r, &err);
		printf("byaddr_r short %d %d\n", e == ERANGE, !r);
	}
	int codes[] = {HOST_NOT_FOUND, TRY_AGAIN, NO_RECOVERY, NO_DATA};
	int ok = 1;
	for (int i = 0; i < 4; i++) {
		ok &= hstrerror(codes[i])[0] != 0;
		for (int k = 0; k < i; k++) ok &= strcmp(hstrerror(codes[i]), hstrerror(codes[k])) != 0;
	}
	printf("hstrerror distinct %d unknown %d\n", ok, hstrerror(999)[0] != 0);
	int p[2];
	pipe(p);
	fflush(stdout);
	int keep = dup(2);
	dup2(p[1], 2);
	h_errno = HOST_NOT_FOUND;
	herror("pre");
	fflush(stderr);
	char m[200] = "";
	int n = read(p[0], m, sizeof m - 1);
	dup2(keep, 2);
	printf("herror %d %d %d\n", !strncmp(m, "pre: ", 5), strstr(m, hstrerror(HOST_NOT_FOUND)) != 0, n > 0 && m[n - 1] == '\n');
	sethostent(0);
	endhostent();
	sethostent(1);
	endhostent();
	he("after hostent calls", gethostbyname("localhost"));
	pthread_t t[32];
	long bad = 0;
	for (long i = 0; i < 32; i++) pthread_create(&t[i], 0, many, (void *)i);
	for (int i = 0; i < 32; i++) { void *v; pthread_join(t[i], &v); bad += (long)v; }
	printf("32 threads bad %ld\n", bad);
	return 0;
}
