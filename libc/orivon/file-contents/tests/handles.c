// File handles: there are none. name_to_handle_at answers as a file system without them, open_by_handle_at as for an ordinary user.
// covers: f:name_to_handle_at f:open_by_handle_at
// linux: no, a Linux file system with handles answers 0 to the first call
#include "t.h"

int main(void) {
  struct { struct file_handle h; unsigned char more[128]; } h;
  int mount, fd = open("f", O_RDWR | O_CREAT, 0644);
  h.h.handle_bytes = 128;
  CK("name_to_handle_at", name_to_handle_at(AT_FDCWD, "f", &h.h, &mount, 0));
  h.h.handle_bytes = 8;
  h.h.handle_type = 1;
  CK("open_by_handle_at", open_by_handle_at(fd, &h.h, O_RDONLY));
  CK("the file still reads", read(fd, &mount, 1));
  return 0;
}
