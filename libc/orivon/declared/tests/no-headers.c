// build: fork
// flags: -std=gnu89 -fno-builtin
// native: -m32
// A program of the old kind: it includes nothing and declares little, and calls the C library and the system by numbers of its own.
extern int open ();
extern char *malloc (), *getenv ();
extern long lseek ();
extern void close ();
extern int free ();
extern int srand (), abs ();
extern double atof (), sqrt ();
static int by_number (left, right) int *left, *right; { return *left - *right; }

main (argc, argv)
int argc; char **argv;
{
  static int numbers[] = {5, 3, 9, 1}; char line[200], *copy; int fd, size = -1, status = -1, ends[2], child; double number; float quarter = 0.25; long long wide = 1LL << 33;
  if (argc > 1) { printf("started again as %s with %s and %s\n", argv[1], argv[2], getenv("OLD") ? getenv("OLD") : "nothing"); fflush(0); return 7; }
  setlinebuf(fdopen(1, "w"));
  umask(0);
  // O_WRONLY | O_CREAT | O_TRUNC, with a mode.
  unlink("old");
  fd = open("old", 01101, 0640); printf("open %d\n", fd >= 0); printf("write %d\n", write(fd, "twelve chars", 12)); close(fd);
  printf("access %d\n", access("old", 4));
  fd = open("old", 0); printf("ioctl %d", ioctl(fd, 0x541B, &size)); printf(" %d\n", size);
  printf("read %d", read(fd, line, 6)); line[6] = 0; printf(" %s\n", line);
  printf("fcntl %d", fcntl(fd, 2, 1)); printf(" %d\n", fcntl(fd, 1)); close(fd);
  copy = malloc(100); strcpy(copy, "copy"); strcat(copy, " made"); printf("%s %d\n", copy, strlen(copy)); free(copy);
  sprintf(line, "%d %s %c %5.2f %lld %g", -1, "text", 'c', 2.5, wide, quarter); puts(line);
  { int a = 0, b = 0; char word[20]; printf("scan %d", sscanf("12 abc 0x1f", "%d %s %x", &a, word, &b)); printf(" %d %s %d\n", a, word, b); }
  qsort(numbers, 4, sizeof (int), by_number); printf("%d %d %d %d\n", numbers[0], numbers[1], numbers[2], numbers[3]);
  number = atof("2.25"); printf("%g %g %d\n", number, sqrt(number), abs(-4, 5));
  srand(3); setenv("OLD", "kept", 1); printf("env %s\n", getenv("OLD"));
  pipe(ends); if ((child = fork()) == 0) { dup2(ends[1], 1); execl("/proc/self/exe", "old", "again", "word", (char *)0); _exit(1); }
  close(ends[1]); size = read(ends[0], line, 199); line[size > 0 ? size : 0] = 0; printf("%s", line);
  waitpid(child, &status, 0); printf("status %d\n", status >> 8);
  unlink("old");
  exit(0, 1);
}
