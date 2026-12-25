// The plain `readdir`, for objects built against an earlier struct dirent (the prebuilt C++ library's std::filesystem,
// Rust's std): d_ino, d_type, then the name, with no d_off and d_reclen between them, and its own DT_ numbers.
#include <dirent.h>
#include <string.h>

struct old_dirent {
  ino_t d_ino;
  unsigned char d_type;
  char d_name[];
};

struct old_dirent *__orivon_plain_readdir(DIR *folder) __asm__("readdir");

// Its DT_ numbers were WASI's file types, with 255 for a socket.
static unsigned char old_type(unsigned char type) {
  switch (type) {
    case DT_BLK: return 1;
    case DT_CHR: return 2;
    case DT_DIR: return 3;
    case DT_REG: return 4;
    case DT_FIFO: return 6;
    case DT_LNK: return 7;
    case DT_SOCK: return 255;
    default: return 0;
  }
}

struct old_dirent *__orivon_plain_readdir(DIR *folder) {
  struct dirent *entry = readdir(folder);
  if (!entry) return 0;
  // In the entry's own room, which is the longer of the two and holds until the next call.
  struct old_dirent *old = (struct old_dirent *)entry;
  unsigned char type = old_type(entry->d_type);
  size_t length = strlen(entry->d_name) + 1;
  old->d_type = type;
  memmove(old->d_name, entry->d_name, length);
  return old;
}
