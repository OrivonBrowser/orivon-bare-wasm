// The OSS names a sound output module compiles against, and what a program without a sound card is told.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

int main(void) {
    const char *labels[] = SOUND_DEVICE_LABELS;
    printf("devices %d, first %s\n", SOUND_MIXER_NRDEVICES, labels[0]);
    printf("devmask %#lx volume %#lx pcm %#lx\n", (unsigned long)SOUND_MIXER_READ_DEVMASK,
           (unsigned long)SOUND_MIXER_WRITE_VOLUME, (unsigned long)SOUND_MIXER_READ_PCM);
    printf("masks %d %d\n", SOUND_MASK_VOLUME, SOUND_MASK_PCM);
    printf("version %#lx formats %#lx float %d\n", (unsigned long)OSS_GETVERSION, (unsigned long)SNDCTL_DSP_GETFMTS, AFMT_S16_NE == AFMT_S16_LE);
    int fd = open("/dev/dsp-that-is-not-there", O_WRONLY);
    printf("open %d %s\n", fd, fd < 0 && errno == ENOENT ? "ENOENT" : "other");
    return 0;
}
