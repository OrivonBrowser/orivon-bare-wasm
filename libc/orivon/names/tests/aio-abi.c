// linux/aio_abi.h compiles on its own, laid out as Linux's.
#include <linux/aio_abi.h>
#include <stddef.h>
#include <stdio.h>

int main(void) {
  printf("iocb %zu at %zu %zu %zu, event %zu, commands %d %d\n", sizeof(struct iocb), offsetof(struct iocb, aio_fildes),
         offsetof(struct iocb, aio_offset), offsetof(struct iocb, aio_resfd), sizeof(struct io_event), IOCB_CMD_PREAD, IOCB_CMD_PWRITEV);
  return 0;
}
