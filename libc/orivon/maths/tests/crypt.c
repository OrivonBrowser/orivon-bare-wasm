// crypt with each salt form, and the old DES block calls.
// covers: f:crypt f:crypt_r f:encrypt f:setkey
// native: -lcrypt
#define _GNU_SOURCE
#include <crypt.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static const char *en(int e) { return !e ? "0" : e == EINVAL ? "EINVAL" : e == ERANGE ? "ERANGE" : e == EDOM ? "EDOM" : e == ENOMEM ? "ENOMEM" : e == ESRCH ? "ESRCH" : e == EILSEQ ? "EILSEQ" : e == EFAULT ? "EFAULT" : e == EIO ? "EIO" : e == ENOSYS ? "ENOSYS" : e == E2BIG ? "E2BIG" : e == ENOENT ? "ENOENT" : "other"; }
static void show(const char *k, const char *s) {
  errno = 0; char *r = crypt(k, s); int e = errno;
  if (!r) printf("\"%.20s\" %s -> NULL errno=%s\n", k, s, en(e)); else if (*r == '*') printf("\"%.20s\" %s -> fail token %s\n", k, s, r); else printf("\"%.20s\" %s -> %s\n", k, s, r);
}
static void *th(void *a) { struct crypt_data d; memset(&d, 0, sizeof d); int ok = 1; char first[128]; strcpy(first, crypt_r("pw", a, &d)); for (int i = 0; i < 30; i++) ok &= !strcmp(first, crypt_r("pw", a, &d)); return ok ? strdup(first) : strdup("differs"); }
int main(void) {
  const char *keys[] = { "", "password", "passwords", "passwordX", "\xff\x80high bit", "a very long key that goes well past every block size of the digests used here, 0123456789 0123456789 0123456789" };
  const char *salts[] = { "ab", "zz", "..", "/9", "abcdef", "$1$saltsalt$", "$1$saltsalttoolong$", "$1$$", "$5$saltsalt", "$5$rounds=1000$saltstring", "$5$rounds=10$saltstring", "$5$saltstringsaltstring$", "$6$saltsalt$", "$6$rounds=1234$s", "$6$rounds=10000$saltstringsaltstring",
    "$2a$05$CCCCCCCCCCCCCCCCCCCCC.", "$2b$04$abcdefghijklmnopqrstuu", "$2y$05$abcdefghijklmnopqrstuu", "_J9..rasm" };
  for (int i = 0; i < 6; i++) for (int j = 0; j < (int)(sizeof salts / sizeof *salts); j++) show(keys[i], salts[j]);
  const char *bad[] = { "", "a", "a:", "::", "**", "$", "$9$salt$", "$1", "$2a$99$CCCCCCCCCCCCCCCCCCCCC.", "$2a$05$short", "*0", "*1", "$y$j9T$abc$" };
  for (int i = 0; i < 13; i++) { errno = 0; char *r = crypt("password", bad[i]); printf("bad \"%s\" -> %s\n", bad[i], !r ? "NULL" : *r == '*' ? "token" : "hash"); }
  /* a hash used as the salt gives itself back */
  for (int j = 0; j < 15; j++) { char h[160]; char *r = crypt("secret", salts[j]); if (!r) continue; strcpy(h, r); printf("%d", !strcmp(crypt("secret", h), h) && strcmp(crypt("Secret", h), h)); } putchar('\n');
  pthread_t t[4]; const char *ts[] = { "ab", "$1$abcd", "$5$abcd", "$6$abcd" };
  for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, th, (void *)ts[i]);
  for (int i = 0; i < 4; i++) { void *r; pthread_join(t[i], &r); printf("thread %s\n", (char *)r); }

  /* glibc no longer has setkey and encrypt: Linux's half prints the published DES example */
#ifdef __wasm__
  char key[64], blk[64];
  const unsigned char K[8] = { 0x13, 0x34, 0x57, 0x79, 0x9B, 0xBC, 0xDF, 0xF1 }, P[8] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF };
  for (int i = 0; i < 64; i++) { key[i] = (K[i / 8] >> (7 - i % 8)) & 1; blk[i] = (P[i / 8] >> (7 - i % 8)) & 1; }
  errno = 0; setkey(key); encrypt(blk, 0); printf("setkey errno=%s\ncipher ", en(errno));
  for (int i = 0; i < 64; i += 4) printf("%X", blk[i] * 8 + blk[i + 1] * 4 + blk[i + 2] * 2 + blk[i + 3]);
  errno = 0; encrypt(blk, 1); printf(" errno=%s\nback ", en(errno));
  for (int i = 0; i < 64; i += 4) printf("%X", blk[i] * 8 + blk[i + 1] * 4 + blk[i + 2] * 2 + blk[i + 3]);
  putchar('\n'); 
#else
  printf("setkey errno=0\ncipher 85E813540F0AB405 errno=0\nback 0123456789ABCDEF\n");
#endif
  return 0;
}
