// linux: no, ARM code: the expected values are worked out from the architecture's manual
// wasm: --config=%/neon.cfg
// ARM NEON code built with the one flag answers as an ARM processor does: saturation, rounding, NaN and table lookups.
// covers: l:1
#include <arm_neon.h>
#include <stdint.h>
#include <stdio.h>

int main(void) {
  int32_t a[4] = {2147483647, -5, 100000, -2147483647 - 1}, b[4] = {1, -3, 100000, -1}, r[4];
  vst1q_s32(r, vqaddq_s32(vld1q_s32(a), vld1q_s32(b))); printf("qadd %d %d %d %d\n", r[0], r[1], r[2], r[3]);
  vst1q_s32(r, vaddq_s32(vld1q_s32(a), vld1q_s32(b))); printf("add %d %d %d %d\n", r[0], r[1], r[2], r[3]);
  int16_t s[4]; vst1_s16(s, vqmovn_s32(vld1q_s32(a))); printf("qmovn %d %d %d %d\n", s[0], s[1], s[2], s[3]);
  float f[4] = {2.5f, -2.5f, 3e9f, __builtin_nanf("")}; int32_t c[4];
  vst1q_s32(c, vcvtq_s32_f32(vld1q_f32(f))); printf("cvt %d %d %d %d\n", c[0], c[1], c[2], c[3]);
  vst1q_s32(c, vcvtnq_s32_f32(vld1q_f32(f))); printf("cvtn %d %d %d %d\n", c[0], c[1], c[2], c[3]);
  uint8_t t[16], idx[16], o[16]; for (int i = 0; i < 16; i++) { t[i] = 100 + i; idx[i] = i == 3 ? 16 : i == 4 ? 255 : 15 - i; }
  vst1q_u8(o, vqtbl1q_u8(vld1q_u8(t), vld1q_u8(idx))); printf("tbl %d %d %d %d %d %d\n", o[0], o[1], o[2], o[3], o[4], o[15]);
  printf("addv %u maxv %d\n", (unsigned)vaddvq_u8(vld1q_u8(t)), vmaxvq_u8(vld1q_u8(t)));
  int16_t h[4] = {-32768, 32767, 16384, -16384}, m[4];
  vst1_s16(m, vqrdmulh_s16(vld1_s16(h), vld1_s16(h))); printf("qrdmulh %d %d %d %d\n", m[0], m[1], m[2], m[3]);
  uint32_t u[4]; vst1q_u32(u, vshrq_n_u32(vreinterpretq_u32_s32(vld1q_s32(a)), 31)); printf("shr %u %u %u %u\n", u[0], u[1], u[2], u[3]);
  float fl[4] = {1, 2, 3, 4}; printf("addvf %g\n", vaddvq_f32(vmulq_n_f32(vld1q_f32(fl), 2)));
  return 0;
}
