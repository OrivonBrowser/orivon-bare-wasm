// qsort, qsort_r and bsearch on patterns that break quicksorts, the linear and hashed and tree searches, and the queue calls.
// covers: f:qsort f:qsort_r f:bsearch f:lfind f:lsearch f:insque f:remque f:hcreate f:hsearch f:hdestroy f:hcreate_r f:hsearch_r f:hdestroy_r f:tsearch f:tfind f:tdelete f:twalk f:tdestroy
// native: -m32 -msse2 -mfpmath=sse
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <search.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char *en(int e) { return !e ? "0" : e == EINVAL ? "EINVAL" : e == ERANGE ? "ERANGE" : e == EDOM ? "EDOM" : e == ENOMEM ? "ENOMEM" : e == ESRCH ? "ESRCH" : e == EILSEQ ? "EILSEQ" : e == EFAULT ? "EFAULT" : e == EIO ? "EIO" : e == ENOSYS ? "ENOSYS" : e == E2BIG ? "E2BIG" : e == ENOENT ? "ENOENT" : "other"; }

static long compares;
static int ci(const void *a, const void *b) { compares++; int x = *(const int *)a, y = *(const int *)b; return (x > y) - (x < y); }
static int cr(const void *a, const void *b, void *u) { return *(int *)u * ci(a, b); }
struct rec { int key, at; char pad[5]; };
static int crec(const void *a, const void *b) { int x = ((const struct rec *)a)->key, y = ((const struct rec *)b)->key; return (x > y) - (x < y); }
static int cbytes3(const void *a, const void *b) { return memcmp(a, b, 3); }
static int cstr(const void *a, const void *b) { return strcmp(a, b); }
static int cp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

/* McIlroy's adversary: makes a plain quicksort quadratic */
static int *adv, gas, solid, cand;
static int cadv(const void *a, const void *b) {
  int x = *(const int *)a, y = *(const int *)b; compares++;
  if (adv[x] == gas && adv[y] == gas) adv[x == cand ? x : y] = solid++;
  if (adv[x] == gas) cand = x; else if (adv[y] == gas) cand = y;
  return adv[x] - adv[y];
}

static void fill(int *v, int n, int pat) {
  for (int i = 0; i < n; i++) v[i] = pat == 0 ? i : pat == 1 ? n - i : pat == 2 ? 7 : pat == 3 ? i % 2 : pat == 4 ? (i < n / 2 ? i : n - i)
    : pat == 5 ? (int)((i * 2654435761u) % 1000) : pat == 6 ? (int)(i * 2654435761u) : pat == 7 ? i % 16 : pat == 8 ? (i == n - 1 ? -1 : i) : (i & 1 ? i : n + i);
}
static int sorted(const int *v, int n, int dir) { for (int i = 1; i < n; i++) if ((long)(v[i] > v[i - 1]) * dir < 0 || (v[i] < v[i - 1]) * dir > 0) return 0; return 1; }

static void *sorter(void *arg) {
  int *v = malloc(200000 * sizeof *v), ok = 1, dir = (intptr_t)arg & 1 ? -1 : 1;
  for (int k = 0; k < 4; k++) { fill(v, 200000, 6); qsort_r(v, 200000, sizeof *v, cr, &dir); ok &= sorted(v, 200000, dir); }
  free(v); return (void *)(intptr_t)ok;
}

static void walk(const void *n, VISIT w, int d) { static const char *nm[] = { "pre", "post", "end", "leaf" }; printf(" %s:%s", nm[w], *(char *const *)n); (void)d; }
static int walk_sum, walk_max, walk_count; static char last[32]; static int in_order = 1;
static void walk2(const void *n, VISIT w, int d) { if (w == postorder || w == leaf) { const char *k = *(char *const *)n; if (strcmp(last, k) >= 0 && *last) in_order = 0; strcpy(last, k); walk_count++; if (d > walk_max) walk_max = d; } }
static int freed; static void fr(void *k) { freed++; free(k); }

int main(void) {
  const int sizes[] = { 0, 1, 2, 3, 7, 8, 100, 1023, 1025, 100000, 1000000 };
  int *v = malloc(1000000 * sizeof *v), *w = malloc(1000000 * sizeof *w);
  for (int s = 0; s < 11; s++) {
    int n = sizes[s], ok = 1; long worst = 0;
    for (int p = 0; p < 10; p++) {
      fill(v, n, p); long long before = 0, after = 0; for (int i = 0; i < n; i++) before += v[i];
      compares = 0; qsort(v, n, sizeof *v, ci); if (compares > worst) worst = compares;
      for (int i = 0; i < n; i++) after += v[i]; ok &= sorted(v, n, 1) && before == after;
    }
    int lg = 1; while ((1 << lg) < n) lg++;
    printf("n=%d ok=%d bounded=%d\n", n, ok, worst <= 4L * n * lg + 16);
  }
  { int n = 100000; adv = malloc(n * sizeof *adv); gas = n - 1; solid = 0; cand = 0;
    for (int i = 0; i < n; i++) { v[i] = i; adv[i] = gas; }
    compares = 0; qsort(v, n, sizeof *v, cadv); int ok = 1; for (int i = 1; i < n; i++) ok &= adv[v[i - 1]] <= adv[v[i]];
    printf("adversary ok=%d bounded=%d\n", ok, compares < 100L * n); }
  /* equal keys: whether they keep their order is what Linux does */
  for (int n = 10; n <= 100000; n *= 10) {
    struct rec *r = malloc(n * sizeof *r); for (int i = 0; i < n; i++) { r[i].key = (i * 7919) % 13; r[i].at = i; }
    qsort(r, n, sizeof *r, crec); int stable = 1; for (int i = 1; i < n; i++) if (r[i - 1].key == r[i].key && r[i - 1].at > r[i].at) stable = 0;
    printf("stable %d %d\n", n, stable); free(r);
  }
  /* element sizes that do not divide a word, and large ones */
  const size_t es[] = { 1, 3, 5, 6, 7, 9, 12, 16, 24, 257, 5000 };
  for (int k = 0; k < 11; k++) {
    size_t e = es[k]; int n = 501; unsigned char *m = malloc(n * e + 2); m[0] = m[n * e + 1] = 0xAA; unsigned char *b = m + 1;
    for (int i = 0; i < n; i++) { unsigned x = (i * 2654435761u) >> 8; for (size_t j = 0; j < e; j++) b[i * e + j] = j == 0 ? x >> 16 : (unsigned char)((x >> 16) + j); }
    if (e >= 3) qsort(b, n, e, cbytes3);
    int ok = 1; for (int i = 0; i < n; i++) { for (size_t j = 1; j < e; j++) if (b[i * e + j] != (unsigned char)(b[i * e] + j)) ok = 0; if (i && e >= 3 && memcmp(b + (i - 1) * e, b + i * e, 3) > 0) ok = 0; }
    printf("elem %zu ok=%d guard=%d\n", e, ok, m[0] == 0xAA && m[n * e + 1] == 0xAA); free(m);
  }
  { int a = 5; qsort(&a, 1, sizeof a, ci); qsort(&a, 0, sizeof a, ci); qsort(NULL, 0, 4, ci); printf("tiny %d\n", a); }
  { pthread_t t[4]; int all = 1; for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, sorter, (void *)(intptr_t)i);
    for (int i = 0; i < 4; i++) { void *r; pthread_join(t[i], &r); all &= (int)(intptr_t)r; } printf("threads %d\n", all); }
  { const char *names[] = { "pear", "apple", "fig", "date", "cherry", "banana", "apple", "" }; qsort(names, 8, sizeof *names, cp); for (int i = 0; i < 8; i++) printf("[%s]", names[i]); putchar('\n'); }

  /* bsearch */
  fill(v, 100000, 0); for (int i = 0; i < 100000; i++) v[i] *= 2;
  int found = 0, missed = 0; for (int k = -2; k < 200002; k++) { int *p = bsearch(&k, v, 100000, sizeof *v, ci); if (p) found += *p == k; else missed++; }
  int k5 = 0; printf("bsearch found=%d missed=%d empty=%d\n", found, missed, bsearch(&k5, v, 0, 4, ci) == 0);

  /* lfind and lsearch */
  { int t[16] = { 5, 3, 9 }; size_t n = 3; int key = 9; int *p = lfind(&key, t, &n, sizeof *t, ci); printf("lfind %ld n=%zu", p ? (long)(p - t) : -1L, n);
    key = 4; p = lfind(&key, t, &n, sizeof *t, ci); printf(" miss=%d n=%zu\n", p == 0, n);
    p = lsearch(&key, t, &n, sizeof *t, ci); printf("lsearch add %ld n=%zu v=%d\n", (long)(p - t), n, *p);
    p = lsearch(&key, t, &n, sizeof *t, ci); printf("lsearch again %ld n=%zu\n", (long)(p - t), n);
    size_t z = 0; p = lsearch(&key, t + 8, &z, sizeof *t, ci); printf("lsearch empty %ld n=%zu\n", (long)(p - t), z); }

  /* insque and remque, linear and circular */
  { struct q { struct q *f, *b; int v; } n[5]; for (int i = 0; i < 5; i++) n[i].v = i;
    n[0].f = n[0].b = (void *)1; insque(&n[0], NULL); printf("first %d %d\n", n[0].f == 0, n[0].b == 0);
    insque(&n[1], &n[0]); insque(&n[2], &n[1]); insque(&n[3], &n[0]); for (struct q *p = &n[0]; p; p = p->f) printf(" %d", p->v); putchar('\n');
    remque(&n[1]); for (struct q *p = &n[0]; p; p = p->f) printf(" %d", p->v); printf(" back %d\n", n[2].b == &n[3]);
    remque(&n[0]); printf("head gone %d\n", n[3].b == 0); remque(&n[2]); printf("tail gone %d\n", n[3].f == 0);
    n[4].f = n[4].b = &n[4]; insque(&n[0], &n[4]); printf("circle %d %d %d %d\n", n[4].f == &n[0], n[4].b == &n[0], n[0].f == &n[4], n[0].b == &n[4]); }

  /* hsearch: the table takes at least as many as asked, finds them all, keeps the first data */
  { printf("hcreate %d\n", hcreate(1000) != 0); char (*keys)[24] = malloc(5000 * 24); int put = 0, got = 0;
    for (int i = 0; i < 1000; i++) { sprintf(keys[i], "key-%d", i); ENTRY e = { keys[i], (void *)(intptr_t)i }; put += hsearch(e, ENTER) != 0; }
    for (int i = 0; i < 1000; i++) { char t[24]; sprintf(t, "key-%d", i); ENTRY e = { t, 0 }, *r = hsearch(e, FIND); got += r && (intptr_t)r->data == i && r->key == keys[i]; }
    ENTRY e = { keys[5], (void *)999 }, *r = hsearch(e, ENTER); printf("put=%d got=%d again=%d\n", put, got, r && (intptr_t)r->data == 5);
    errno = 0; ENTRY m = { "nothing", 0 }; r = hsearch(m, FIND); printf("miss %d errno=%s\n", r == 0, en(errno));
    hdestroy(); printf("again %d\n", hcreate(0) != 0); hdestroy(); }
  { struct hsearch_data h; memset(&h, 0, sizeof h); struct hsearch_data g; memset(&g, 0, sizeof g);
    printf("hcreate_r %d %d\n", hcreate_r(10, &h) != 0, hcreate_r(0, &g) != 0);
    char keys[64][8]; int put = 0, full = 0, er = 0;
    for (int i = 0; i < 64; i++) { sprintf(keys[i], "%d", i); ENTRY e = { keys[i], (void *)(intptr_t)i }, *r; errno = 0; if (hsearch_r(e, ENTER, &r, &h)) put++; else { full = r == 0; er = errno; break; } }
    /* POSIX lets the table take more than was asked: glibc stops when it is full, musl grows */
    printf("took at least 10: %d\n", put >= 10); (void)full; (void)er;
    int got = 0; for (int i = 0; i < put; i++) { ENTRY e = { keys[i], 0 }, *r; got += hsearch_r(e, FIND, &r, &h) && (intptr_t)r->data == i; }
    ENTRY e = { keys[0], 0 }, *r = (void *)1; errno = 0; int f = hsearch_r(e, FIND, &r, &g); printf("all=%d other table %d null=%d errno=%s\n", got == put, f, r == 0, en(errno));
    hdestroy_r(&h); hdestroy_r(&g); printf("after destroy, a new table %d\n", hcreate_r(10, &h) != 0); hdestroy_r(&h); errno = 0; int c = hcreate_r(5, NULL); printf("null table %d errno=%s\n", c, en(errno)); }

  /* trees */
  { void *root = 0; const char *k[] = { "m", "f", "t", "b", "h", "p", "x" };
    for (int i = 0; i < 7; i++) { char **r = tsearch(k[i], &root, cstr); printf("%s", *r); }
    printf(" again=%d\n", *(const char **)tsearch("h", &root, cstr) == k[4]);
    printf("find %s miss=%d empty=%d\n", *(char **)tfind("p", &root, cstr), tfind("q", &root, cstr) == 0, ({ void *none = 0; tfind("a", &none, cstr) == 0; }));
    twalk(root, walk); putchar('\n');
    printf("delete miss=%d\n", tdelete("q", &root, cstr) == 0);
    char **par = tdelete("b", &root, cstr); printf("delete b parent=%s\n", par ? *par : "-");
    for (int i = 0; i < 7; i++) if (i != 3) printf("%d", tdelete(k[i], &root, cstr) != 0);
    printf(" empty=%d\n", root == 0); twalk(root, walk); }
  { void *root = 0; for (int i = 0; i < 100000; i++) { char *s = malloc(16); sprintf(s, "%07d", i); tsearch(s, &root, cstr); }
    twalk(root, walk2); printf("count=%d ordered=%d balanced=%d\n", walk_count, in_order, walk_max < 40);
    for (int i = 0; i < 100000; i += 2) { char t[16]; sprintf(t, "%07d", i); char **f = tfind(t, &root, cstr); char *own = *f; tdelete(t, &root, cstr); free(own); }
    walk_count = 0; *last = 0; twalk(root, walk2); printf("after half count=%d ordered=%d\n", walk_count, in_order);
    tdestroy(root, fr); printf("freed=%d\n", freed); tdestroy(NULL, fr); }
  return 0;
}
