/* <cpuid.h>: there is no x86 processor to ask. Every leaf is refused, so a program that chooses its code by the processor's
 * features takes its plain path. */
#ifndef ORIVON_COMPAT_CPUID_H
#define ORIVON_COMPAT_CPUID_H
#define __cpuid(level, a, b, c, d) do { (void)(level); (a) = (b) = (c) = (d) = 0; } while (0)
#define __cpuid_count(level, count, a, b, c, d) do { (void)(level); (void)(count); (a) = (b) = (c) = (d) = 0; } while (0)
static __inline__ unsigned int __get_cpuid_max(unsigned int leaf, unsigned int *signature) { (void)leaf; if (signature) *signature = 0; return 0; }
static __inline__ int __get_cpuid(unsigned int leaf, unsigned int *a, unsigned int *b, unsigned int *c, unsigned int *d) {
  (void)leaf; *a = *b = *c = *d = 0; return 0;
}
static __inline__ int __get_cpuid_count(unsigned int leaf, unsigned int count, unsigned int *a, unsigned int *b, unsigned int *c, unsigned int *d) {
  (void)leaf; (void)count; *a = *b = *c = *d = 0; return 0;
}
#endif
