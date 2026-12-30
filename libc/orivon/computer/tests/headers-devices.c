// linux: no, a machine may have these devices and register structures, which the table says this system has not
// The constants of the device headers compile and opening their devices fails; the register headers compile without structures.
// covers: h:sys/cachectl.h h:sys/kd.h h:sys/mtio.h h:sys/soundcard.h h:sys/vt.h h:sys/procfs.h h:sys/ucontext.h h:sys/user.h h:scsi/scsi.h h:scsi/scsi_ioctl.h h:scsi/sg.h
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/cachectl.h>
#include <sys/kd.h>
#include <sys/mtio.h>
#include <sys/procfs.h>
#include <sys/soundcard.h>
#include <sys/ucontext.h>
#include <sys/user.h>
#include <sys/vt.h>
#include <scsi/scsi.h>
#include <scsi/scsi_ioctl.h>
#include <scsi/sg.h>
#include <sys/ioctl.h>
#include <unistd.h>

int main(void) {
  char b[64];
  printf("cacheflush %d\n", cacheflush(b, sizeof b, BCACHE));
  printf("kd %x %x %x\n", KDGETMODE, KD_TEXT, KDGKBTYPE);
  printf("mtio %zu %d %d\n", sizeof(struct mtop), MTFSF, MTREW);
  printf("soundcard %x %d %d\n", AFMT_S16_LE, SNDCTL_DSP_SPEED != 0, SOUND_MIXER_VOLUME);
  printf("vt %x %x\n", VT_GETSTATE, VT_ACTIVATE);
  printf("scsi %x %x %x %x\n", INQUIRY, READ_10, TEST_UNIT_READY, SCSI_IOCTL_GET_IDLUN);
  printf("sg %x %d %zu\n", SG_IO, SG_DXFER_FROM_DEV, sizeof(((struct sg_io_hdr *)0)->cmd_len));
  const char *dev[] = {"/dev/tty0", "/dev/dsp", "/dev/mixer", "/dev/nst0", "/dev/st0", "/dev/sg0", "/dev/sda", "/dev/fb0"};
  for (int i = 0; i < 8; i++) {
    errno = 0;
    int fd = open(dev[i], O_RDWR);
    printf("%s %s\n", dev[i], fd >= 0 ? "OPENS" : errno == ENOENT ? "ENOENT" : strerror(errno));
  }
  printf("kd ioctl on a file %d %s\n", ioctl(1, KDGETMODE, b), errno == ENOTTY || errno == EINVAL ? "ENOTTY" : strerror(errno));
  return 0;
}
