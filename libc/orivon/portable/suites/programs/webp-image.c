/* Decodes a WebP picture, compares it with the pixels its makers published, then encodes and decodes it both ways. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <webp/decode.h>
#include <webp/encode.h>
#include "picture.h" /* webp[] and ppm[], written by webp.sh */
#include "sum.h"

int main(void) {
  int width, height;
  uint8_t *rgb = WebPDecodeRGB(webp, sizeof webp, &width, &height);
  if (rgb == NULL) return 1;
  size_t size = (size_t)width * height * 3, header = sizeof ppm - size, equal = 0;
  for (size_t at = 0; at < size; at++) equal += rgb[at] == ppm[header + at];
  printf("decoded %dx%d, sum %016llx, %zu of %zu bytes as published\n", width, height, (unsigned long long)fnv(rgb, size), equal, size);
  uint8_t *lossy, *lossless;
  size_t small = WebPEncodeRGB(rgb, width, height, width * 3, 75, &lossy), whole = WebPEncodeLosslessRGB(rgb, width, height, width * 3, &lossless);
  printf("lossy %zu bytes, sum %016llx\n", small, (unsigned long long)fnv(lossy, small));
  printf("lossless %zu bytes, sum %016llx\n", whole, (unsigned long long)fnv(lossless, whole));
  uint8_t *back = WebPDecodeRGB(lossless, whole, &width, &height);
  printf("lossless back %s\n", back && memcmp(back, rgb, size) == 0 ? "same" : "WRONG");
  uint8_t *rgba = WebPDecodeRGBA(lossy, small, &width, &height);
  printf("lossy back sum %016llx\n", (unsigned long long)fnv(rgba, (size_t)width * height * 4));
#ifdef __SSE2__
  fputs("built with SSE2\n", stderr);
#endif
#ifdef __ARM_NEON
  fputs("built with NEON\n", stderr);
#endif
  return 0;
}
