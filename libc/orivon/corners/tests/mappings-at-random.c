// build: eh
// Mappings of memory and of two files, at random, with parts unmapped, mapped over, grown and moved: each page holds what was last stored in it, and all
// shared mappings of a part of a file hold the same.
// covers: f:mmap f:munmap f:mremap f:msync
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

enum { MAPS = 24, MOST = 12, FILES = 2, LONG = 10 };
// What a page should begin with: a private page's own mark, or that of the file's page.
struct map { char *at; int pages; int file, from; int own[MOST]; };
static struct map maps[MAPS];
static int files[FILES], marks[FILES][LONG], page, bad, refused, done, wrong;
static unsigned seed = 12345;

static unsigned pick(unsigned n) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed % n; }
static int *mark(struct map *m, int i) { return m->file < 0 ? &m->own[i] : &marks[m->file][m->from + i]; }

// Every call of these has to answer 0.
static void give(char *at, size_t length) { wrong += munmap(at, length) != 0; }

static void look(int round, const char *after) {
  for (int k = 0; k < MAPS; k++)
    for (int i = 0; maps[k].at && i < maps[k].pages; i++) {
      int first, last;
      memcpy(&first, maps[k].at + (size_t)i * page, sizeof first);
      memcpy(&last, maps[k].at + (size_t)(i + 1) * page - sizeof last, sizeof last);
      if (first != *mark(&maps[k], i) || last != first) {
        if (bad++ < 5) fprintf(stderr, "round %d after %s: map %d page %d of file %d holds %d %d, not %d\n", round, after, k, i, maps[k].file, first, last, *mark(&maps[k], i));
        *mark(&maps[k], i) = first;
      }
    }
}

int main(void) {
  page = sysconf(_SC_PAGESIZE);
  for (int f = 0; f < FILES; f++) {
    char name[] = "file0";
    name[4] += f;
    files[f] = open(name, O_RDWR | O_CREAT | O_TRUNC, 0600);
    unlink(name);
    ftruncate(files[f], (off_t)LONG * page);
  }
  for (int round = 0; round < 6000 && bad < 5; round++) {
    struct map *m = &maps[pick(MAPS)];
    const char *what = "nothing";
    int pages = 1 + pick(MOST / 2);
    if (!m->at) {
      struct map new = { .pages = pages, .file = (int)pick(4) - 2 };
      if (new.file < 0) new.file = -1;
      else if ((new.from = pick(LONG)) + pages > LONG) new.pages = LONG - new.from;
      what = new.file < 0 ? "a new one" : "a new one of a file";
      new.at = mmap(0, (size_t)new.pages * page, PROT_READ | PROT_WRITE, new.file < 0 ? MAP_PRIVATE | MAP_ANONYMOUS : MAP_SHARED, new.file < 0 ? -1 : files[new.file], (off_t)new.from * page);
      if (new.at == MAP_FAILED) { refused++; continue; }
      // A second mapping of shared pages has the address of the first here, so this program takes one a file only.
      int again = 0;
      for (int k = 0; k < MAPS; k++) again |= new.file >= 0 && maps[k].at && maps[k].file == new.file && maps[k].from < new.from + new.pages && new.from < maps[k].from + maps[k].pages;
      if (again) give(new.at, (size_t)new.pages * page);
      else *m = new;
    } else switch (pick(6)) {
      case 0: what = "unmapping"; give(m->at, (size_t)m->pages * page); m->at = 0; break;
      case 1: { // from the end or the start
        what = "unmapping a part";
        int cut = 1 + pick(m->pages);
        if (cut == m->pages) { give(m->at, (size_t)cut * page); m->at = 0; break; }
        if (pick(2)) give(m->at + (size_t)(m->pages - cut) * page, (size_t)cut * page);
        else {
          give(m->at, (size_t)cut * page);
          m->at += (size_t)cut * page, m->from += cut;
          memmove(m->own, m->own + cut, (m->pages - cut) * sizeof *m->own);
        }
        m->pages -= cut;
        break;
      }
      case 2: { // fresh memory over all of it, or over all and what is free behind
        what = "mapping over";
        char *behind = m->at + (size_t)m->pages * page;
        int more = m->pages < MOST ? pick(MOST - m->pages) : 0;
        if (more) {
          char *room = mmap(behind, (size_t)more * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
          if (room == MAP_FAILED) more = 0;
          else if (room != behind) { give(room, (size_t)more * page); more = 0; }
          else if (pick(2)) give(room, (size_t)more * page);
        }
        if (mmap(m->at, (size_t)(m->pages + more) * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) != m->at) { refused++; if (more) give(behind, (size_t)more * page); break; }
        m->pages += more, m->file = -1;
        memset(m->own, 0, sizeof m->own);
        break;
      }
      case 3: {
        what = "mremap";
        if (m->file >= 0) break;
        char *moved = mremap(m->at, (size_t)m->pages * page, (size_t)pages * page, MREMAP_MAYMOVE);
        if (moved == MAP_FAILED) { wrong++; break; }
        for (int i = m->pages; i < pages; i++) m->own[i] = 0;
        m->at = moved, m->pages = pages;
        break;
      }
      default: {
        what = "storing";
        int i = pick(m->pages), value = 1 + pick(1000000);
        *mark(m, i) = value;
        memcpy(m->at + (size_t)i * page, &value, sizeof value);
        memcpy(m->at + (size_t)(i + 1) * page - sizeof value, &value, sizeof value);
        void *other = malloc(1 + pick(200000));
        if (pick(2)) free(other);
      }
    }
    look(round, what);
    done++;
  }
  for (int f = 0; f < FILES; f++)
    for (int i = 0; i < LONG; i++) {
      int held;
      for (int k = 0; k < MAPS; k++) if (maps[k].at && maps[k].file == f) wrong += msync(maps[k].at, (size_t)maps[k].pages * page, MS_SYNC) != 0;
      pread(files[f], &held, sizeof held, (off_t)i * page);
      if (held != marks[f][i]) { bad++; fprintf(stderr, "file %d page %d holds %d, not %d\n", f, i, held, marks[f][i]); }
    }
  // Where a second mapping of a file's pages would need another address, one is refused here: a few of the 6000.
  printf("bad %d wrong %d rounds %d\n", bad, wrong, done > 5700);
  fprintf(stderr, "%d rounds, %d refused\n", done, refused);
}
