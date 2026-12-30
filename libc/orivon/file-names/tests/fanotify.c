// fanotify without privileges: what is asked of the sentence is EPERM, which is what Linux answers a privileged class for an ordinary user.
// linux: no, the table says it is refused with EPERM
// covers: f:fanotify_init f:fanotify_mark
#include <fcntl.h>
#include <sys/fanotify.h>
#include <unistd.h>
#include "say.h"
int main(void) {
  R("init content class", fanotify_init(FAN_CLASS_CONTENT, O_RDONLY));
  R("init unlimited", fanotify_init(FAN_CLASS_NOTIF | FAN_UNLIMITED_QUEUE, O_RDONLY));
  R("mark without a group", fanotify_mark(99, FAN_MARK_ADD, FAN_OPEN, AT_FDCWD, "."));
  return 0;
}
