// pipe() given nowhere to write the two numbers.
// covers: f:pipe
#include "common.h"

int main(void) {
  SAY("pipe NULL", pipe(0));
  return 0;
}
