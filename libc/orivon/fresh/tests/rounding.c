// A program that rounds one way for a bound asks for the mode, and goes on to the nearest where it is refused.
// covers: f:fegetround f:fesetround
#include <fenv.h>
#include <stdio.h>

int main(void) {
    int modes[] = { FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO };
    for (int i = 0; i < 3; i++)
        printf("mode %d: asked, and nearest is still right: %d\n", i, fesetround(modes[i]) == 0 ? fegetround() == modes[i] : fegetround() == FE_TONEAREST);
    printf("back to nearest: %d\n", fesetround(FE_TONEAREST) == 0 && fegetround() == FE_TONEAREST);
    return 0;
}
