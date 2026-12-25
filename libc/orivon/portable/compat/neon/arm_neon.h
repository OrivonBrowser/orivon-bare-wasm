/* <arm_neon.h> over WebAssembly vectors: SIMDe's NEON (MIT, ../simde/COPYING) under ARM's own names. */
#ifndef ORIVON_COMPAT_ARM_NEON_H
#define ORIVON_COMPAT_ARM_NEON_H
/* NEON's names only: SIMDe's x86 headers, which it takes in, must not define Intel's names or ask an x86 compiler's builtins. */
#define SIMDE_ARM_NEON_A32V7_ENABLE_NATIVE_ALIASES
#define SIMDE_ARM_NEON_A32V8_ENABLE_NATIVE_ALIASES
#define SIMDE_ARM_NEON_A64V8_ENABLE_NATIVE_ALIASES
#define SIMDE_X86_MMX_NO_NATIVE
#define SIMDE_X86_SSE_NO_NATIVE
#define SIMDE_X86_SSE2_NO_NATIVE
#define SIMDE_X86_SSE3_NO_NATIVE
#define SIMDE_X86_SSSE3_NO_NATIVE
#define SIMDE_X86_SSE4_1_NO_NATIVE
#include "../simde/arm/neon.h"
#endif
