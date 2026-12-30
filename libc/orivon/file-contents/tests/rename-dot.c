// rename of "." and onto ".".
// covers: f:rename
#include "t.h"

int main(void) {
  mkdir("top", 0755);
  chdir("top");
  put("f", "f");
  CK("rename .", rename(".", "q"));
  CK("rename to .", rename("f", "."));
  return 0;
}
