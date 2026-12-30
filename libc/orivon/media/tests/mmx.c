// covers: l:1
// The MMX intrinsics of <mmintrin.h>, each over values that reach every lane's edges: the same answers as on Linux.
// wasm: --config=%/x86.cfg
#include <mmintrin.h>
#include <stdio.h>

static const long long V[] = {0, -1, 1, 0x7f7f7f7f7f7f7f7fLL, (long long)0x8080808080808080ULL, 0x0123456789abcdefLL, (long long)0xfedcba9876543210ULL, 0x7fff80007fffffffLL, (long long)0x80000000ffff0001ULL, 0x00ff00fe7fff7ffeLL};
#define N (sizeof V / sizeof *V)
static unsigned long long h;
static void mix(__m64 v) { h = (h ^ (unsigned long long)_mm_cvtm64_si64(v)) * 1099511628211ULL; }
static void done(const char *name) {
  printf("%s %016llx\n", name, h);
  h = 1469598103934665603ULL;
}

int main(void) {
  h = 1469598103934665603ULL;
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_add_pi8(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_add_pi8");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_add_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_add_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_add_pi32(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_add_pi32");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_add_si64(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_add_si64");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_sub_pi8(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_sub_pi8");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_sub_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_sub_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_sub_pi32(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_sub_pi32");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_sub_si64(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_sub_si64");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_adds_pi8(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_adds_pi8");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_adds_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_adds_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_adds_pu8(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_adds_pu8");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_adds_pu16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_adds_pu16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_subs_pi8(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_subs_pi8");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_subs_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_subs_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_subs_pu8(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_subs_pu8");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_subs_pu16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_subs_pu16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_mulhi_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_mulhi_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_mullo_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_mullo_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_and_si64(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_and_si64");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_andnot_si64(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_andnot_si64");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_or_si64(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_or_si64");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_xor_si64(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_xor_si64");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_cmpeq_pi8(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_cmpeq_pi8");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_cmpeq_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_cmpeq_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_cmpeq_pi32(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_cmpeq_pi32");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_cmpgt_pi8(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_cmpgt_pi8");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_cmpgt_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_cmpgt_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_cmpgt_pi32(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_cmpgt_pi32");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_unpacklo_pi8(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_unpacklo_pi8");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_unpacklo_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_unpacklo_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_unpacklo_pi32(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_unpacklo_pi32");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_unpackhi_pi8(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_unpackhi_pi8");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_unpackhi_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_unpackhi_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_unpackhi_pi32(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_unpackhi_pi32");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_madd_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_madd_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_packs_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_packs_pi16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_packs_pu16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_packs_pu16");
  for (unsigned i = 0; i < N; i++) for (unsigned j = 0; j < N; j++) mix(_mm_packs_pi32(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(V[j])));
  done("_mm_packs_pi32");
  for (unsigned i = 0; i < N; i++) for (int c = 0; c <= 66; c++) { mix(_mm_sll_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(c))); mix(_mm_slli_pi16(_mm_cvtsi64_m64(V[i]), c)); }
  done("_mm_sll_pi16");
  for (unsigned i = 0; i < N; i++) for (int c = 0; c <= 66; c++) { mix(_mm_sll_pi32(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(c))); mix(_mm_slli_pi32(_mm_cvtsi64_m64(V[i]), c)); }
  done("_mm_sll_pi32");
  for (unsigned i = 0; i < N; i++) for (int c = 0; c <= 66; c++) { mix(_mm_sll_si64(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(c))); mix(_mm_slli_si64(_mm_cvtsi64_m64(V[i]), c)); }
  done("_mm_sll_si64");
  for (unsigned i = 0; i < N; i++) for (int c = 0; c <= 66; c++) { mix(_mm_srl_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(c))); mix(_mm_srli_pi16(_mm_cvtsi64_m64(V[i]), c)); }
  done("_mm_srl_pi16");
  for (unsigned i = 0; i < N; i++) for (int c = 0; c <= 66; c++) { mix(_mm_srl_pi32(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(c))); mix(_mm_srli_pi32(_mm_cvtsi64_m64(V[i]), c)); }
  done("_mm_srl_pi32");
  for (unsigned i = 0; i < N; i++) for (int c = 0; c <= 66; c++) { mix(_mm_srl_si64(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(c))); mix(_mm_srli_si64(_mm_cvtsi64_m64(V[i]), c)); }
  done("_mm_srl_si64");
  for (unsigned i = 0; i < N; i++) for (int c = 0; c <= 66; c++) { mix(_mm_sra_pi16(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(c))); mix(_mm_srai_pi16(_mm_cvtsi64_m64(V[i]), c)); }
  done("_mm_sra_pi16");
  for (unsigned i = 0; i < N; i++) for (int c = 0; c <= 66; c++) { mix(_mm_sra_pi32(_mm_cvtsi64_m64(V[i]), _mm_cvtsi64_m64(c))); mix(_mm_srai_pi32(_mm_cvtsi64_m64(V[i]), c)); }
  done("_mm_sra_pi32");
  mix(_mm_setzero_si64());
  mix(_mm_cvtsi32_si64(-5));
  mix(_mm_set_pi32(1, -2));
  mix(_mm_setr_pi32(1, -2));
  mix(_mm_set1_pi32(-7));
  mix(_mm_set_pi16(1, -2, 3, -4));
  mix(_mm_setr_pi16(1, -2, 3, -4));
  mix(_mm_set1_pi16(-300));
  mix(_mm_set_pi8(1, -2, 3, -4, 5, -6, 7, -8));
  mix(_mm_setr_pi8(1, -2, 3, -4, 5, -6, 7, -8));
  mix(_mm_set1_pi8(-3));
  mix(_m_paddw(_mm_set1_pi16(1), _mm_set1_pi16(2)));
  done("set");
  printf("to int %d\n", _mm_cvtsi64_si32(_mm_set_pi32(3, -9)));
  _mm_empty();
  return 0;
}
