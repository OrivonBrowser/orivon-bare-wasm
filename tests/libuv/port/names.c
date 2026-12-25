/* A thread's name is kept: by itself and as another thread asks. */
#include "check.h"

static uv_sem_t named, asked;
static void worker(void* arg) {
  char name[32] = "";
  OK(uv_thread_setname("worker-one"));
  uv_thread_t self = uv_thread_self();
  OK(uv_thread_getname(&self, name, sizeof(name)));
  CHECK(strcmp(name, "worker-one") == 0);
  uv_sem_post(&named);
  uv_sem_wait(&asked);
}

int main(void) {
  uv_thread_t thread, self = uv_thread_self();
  char name[32] = "";

  OK(uv_sem_init(&named, 0));
  OK(uv_sem_init(&asked, 0));
  OK(uv_thread_setname("first"));
  OK(uv_thread_getname(&self, name, sizeof(name)));
  CHECK(strcmp(name, "first") == 0);
  OK(uv_thread_create(&thread, worker, NULL));
  uv_sem_wait(&named);
  OK(uv_thread_getname(&thread, name, sizeof(name)));
  CHECK(strcmp(name, "worker-one") == 0);
  uv_sem_post(&asked);
  OK(uv_thread_join(&thread));
  return VERDICT();
}
