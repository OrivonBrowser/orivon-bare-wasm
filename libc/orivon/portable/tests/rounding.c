// flags: -fno-builtin
// Rounding to nearest, the one mode there is here: what the rint family answers in it, and the calls that keep the environment.
// covers: f:fegetenv f:fegetround f:feholdexcept f:fesetenv f:fesetround f:feupdateenv f:lrint f:nearbyint f:rint f:round
#include <fenv.h>
#include <math.h>
#include <stdio.h>

int main(void) {
  volatile double values[] = { 0.5, 1.5, 2.5, -2.5, 3.49999, -0.0 };
  for (int i = 0; i < 6; i++)
    printf("%g: rint %g nearbyint %g lrint %ld round %g\n", values[i], rint(values[i]), nearbyint(values[i]), lrint(values[i]), round(values[i]));
  printf("mode nearest %d, set %d\n", fegetround() == FE_TONEAREST, fesetround(FE_TONEAREST));
  fenv_t saved;
  printf("hold %d", feholdexcept(&saved));
  printf(" update %d get %d set %d\n", feupdateenv(&saved), fegetenv(&saved), fesetenv(&saved));
  return 0;
}
