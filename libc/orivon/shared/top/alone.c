// Whether the calling thread is the only one the library's list holds.
#include "pthread_impl.h"

hidden int __orivon_alone(void) {
  return __pthread_self()->next == __pthread_self();
}
