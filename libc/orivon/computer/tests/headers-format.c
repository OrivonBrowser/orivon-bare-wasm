// native: -lcrypt -lutil -lresolv
// The headers of the formats programs exchange with files: sizes, offsets and magic of each, and the rest of the last group used.
// covers: h:ar.h h:cpio.h h:crypt.h h:elf.h h:tar.h h:aio.h h:lastlog.h h:link.h h:mntent.h h:pty.h h:resolv.h h:ucontext.h h:ulimit.h h:utmp.h h:utmpx.h h:wordexp.h
#define _GNU_SOURCE
#include <aio.h>
#include <ar.h>
#include <cpio.h>
#include <crypt.h>
#include <elf.h>
#include <lastlog.h>
#include <link.h>
#include <mntent.h>
#include <pty.h>
#include <resolv.h>
#include <tar.h>
#include <ucontext.h>
#include <ulimit.h>
#include <utmp.h>
#include <utmpx.h>
#include <wordexp.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define O(s, f) printf(" %s=%zu", #f, offsetof(s, f))
#define S(s) printf("%s size=%zu", #s, sizeof(s))

static int phdrs;
static int each(struct dl_phdr_info *i, size_t n, void *d) { (void)i; (void)n; (void)d; phdrs++; return 0; }

int main(void) {
  S(struct ar_hdr); O(struct ar_hdr, ar_name); O(struct ar_hdr, ar_date); O(struct ar_hdr, ar_size); O(struct ar_hdr, ar_fmag); puts("");
  printf("ar %d %s %d\n", SARMAG, ARMAG[7] == '\n' ? "nl" : "?", (int)strlen(ARFMAG));
  printf("cpio %o %o %o %s\n", C_ISDIR, C_ISREG, C_IRUSR, MAGIC);
  printf("tar %s %s %c %c %c %o\n", TMAGIC, TVERSION, REGTYPE, DIRTYPE, SYMTYPE, TSUID);
  printf("elf %s %d %d %d %d %d %d\n", ELFMAG + 1, ELFCLASS32, ELFDATA2LSB, ET_DYN, EM_X86_64, EM_AARCH64, EM_386);
  S(Elf32_Ehdr); O(Elf32_Ehdr, e_entry); O(Elf32_Ehdr, e_shoff); puts("");
  S(Elf64_Ehdr); O(Elf64_Ehdr, e_entry); O(Elf64_Ehdr, e_shoff); O(Elf64_Ehdr, e_shstrndx); puts("");
  S(Elf64_Phdr); O(Elf64_Phdr, p_offset); O(Elf64_Phdr, p_memsz); puts("");
  S(Elf64_Shdr); O(Elf64_Shdr, sh_offset); O(Elf64_Shdr, sh_entsize); puts("");
  S(Elf32_Sym); puts(""); S(Elf64_Sym); O(Elf64_Sym, st_value); puts(""); S(Elf64_Rela); puts(""); S(Elf64_Dyn); puts("");
  printf("st %d %d %d\n", ELF64_ST_BIND(0x12), ELF64_ST_TYPE(0x12), (int)ELF64_R_SYM(0x500000007ull));
  struct aiocb cb = {0}; const char msg[] = "aio"; int fd = open("aio.bin", O_RDWR | O_CREAT | O_TRUNC, 0600);
  cb.aio_fildes = fd; cb.aio_buf = (void *)msg; cb.aio_nbytes = 3;
  int w = aio_write(&cb); const struct aiocb *l[] = {&cb};
  while (aio_error(&cb) == EINPROGRESS) aio_suspend(l, 1, 0);
  printf("aio %d %d %zd\n", w, aio_error(&cb), aio_return(&cb));
  printf("link %d\n", dl_iterate_phdr(each, 0) == 0);
  FILE *m = fopen("mtab", "w"); struct mntent me = {"dev", "/mnt/a b", "ext4", "rw,noatime", 1, 2}; addmntent(m, &me); fclose(m);
  m = setmntent("mtab", "r"); struct mntent *g = getmntent(m);
  printf("mnt '%s' '%s' %s %s %d %d %d\n", g->mnt_fsname, g->mnt_dir, g->mnt_type, g->mnt_opts, g->mnt_freq, g->mnt_passno, hasmntopt(g, "noatime") != 0);
  struct mntent g2; char mb[256]; rewind(m); int m1 = getmntent_r(m, &g2, mb, sizeof mb) != 0; int m2 = getmntent_r(m, &g2, mb, sizeof mb) == 0; printf("mnt_r %d %d\n", m1, m2); endmntent(m);
  struct crypt_data cd = {0};
  char *h = crypt_r("password", "$1$saltsalt$", &cd); printf("crypt %s\n", h ? h : "none");
  int am, as; char nm[64]; printf("pty %d\n", openpty(&am, &as, nm, 0, 0)); printf("pty name %d\n", strncmp(nm, "/dev/pts/", 9) == 0);
  unsigned char q[64]; printf("resolv %d\n", res_mkquery(QUERY, "a.example", C_IN, T_A, 0, 0, 0, q, sizeof q));
  ucontext_t uc; volatile int n = 0; getcontext(&uc); if (++n < 3) setcontext(&uc); printf("ucontext %d\n", n);
  printf("ulimit %d\n", ulimit(UL_GETFSIZE) > 0);
  // The time field is 4 bytes on x86-64 and 8 on arm64, so only the names are compared.
  printf("lastlog %zu %zu\n", sizeof(((struct lastlog *)0)->ll_line), sizeof(((struct lastlog *)0)->ll_host)); printf("utmp %d %d %d %zu\n", UT_NAMESIZE, UT_LINESIZE, UT_HOSTSIZE, sizeof(((struct utmp *)0)->ut_id));
  printf("utmpx %d %d %d\n", USER_PROCESS, DEAD_PROCESS, BOOT_TIME);
  wordexp_t we; int r = wordexp("a \"b c\" $HOME_NOT_SET_X d", &we, 0);
  printf("wordexp %d %zu %s %s\n", r, we.we_wordc, we.we_wordv[0], we.we_wordv[1]);
  unlink("aio.bin"); unlink("mtab");
  return 0;
}
