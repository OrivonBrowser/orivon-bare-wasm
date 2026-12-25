/* Writes a picture as JPEG in memory and decodes it, with stb_image's NEON path when the flags ask for NEON. */
#include <stdio.h>
#include <stdlib.h>
#ifdef __ARM_NEON
#define STBI_NEON
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image.h>
#include <stb_image_write.h>
#include "sum.h"

static unsigned char file[1 << 20];
static int used;
static void keep(void *context, void *data, int size) { (void)context; memcpy(file + used, data, size); used += size; }

int main(void) {
  static unsigned char pixels[240 * 320 * 3];
  for (int y = 0; y < 240; y++)
    for (int x = 0; x < 320; x++) {
      unsigned char *p = pixels + (y * 320 + x) * 3;
      p[0] = x * 255 / 320; p[1] = y; p[2] = (x * y) ^ (x >> 3);
    }
  const int qualities[] = { 40, 90, 100 };
  for (int i = 0; i < 3; i++) {
    used = 0;
    stbi_write_jpg_to_func(keep, NULL, 320, 240, 3, pixels, qualities[i]);
    int width, height, channels;
    unsigned char *out = stbi_load_from_memory(file, used, &width, &height, &channels, 3);
    if (out == NULL) return 1;
    printf("quality %d: %d bytes, %dx%d, sum %016llx\n", qualities[i], used, width, height, (unsigned long long)fnv(out, (size_t)width * height * 3));
    stbi_image_free(out);
  }
#ifdef __ARM_NEON
  fputs("built with NEON\n", stderr);
#endif
  return 0;
}
