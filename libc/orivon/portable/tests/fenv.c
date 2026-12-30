// flags: -fno-builtin
// The names a program that watches floating point exceptions asks for. Linux sets the flags and can trap; where neither
// is possible, fetestexcept answers that nothing was raised and the asking calls fail, which a program is to check.
// covers: f:fegetround f:feraiseexcept f:fesetexceptflag f:fetestexcept f:feupdateenv
#include <fenv.h>
#include <stdio.h>

int main(void) {
    int all = FE_INVALID | FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT;
    printf("all is the five: %d, distinct %d\n", FE_ALL_EXCEPT == all,
           FE_INVALID + FE_DIVBYZERO + FE_OVERFLOW + FE_UNDERFLOW + FE_INEXACT == all);
    printf("roundings distinct: %d\n", FE_TONEAREST != FE_DOWNWARD && FE_DOWNWARD != FE_UPWARD && FE_UPWARD != FE_TOWARDZERO && FE_TOWARDZERO != FE_TONEAREST);
    int cleared = feclearexcept(FE_ALL_EXCEPT);
    printf("clear %d, then test %d\n", cleared, fetestexcept(FE_ALL_EXCEPT));
    printf("nearest %d\n", fegetround() == FE_TONEAREST);
    printf("raise none %d\n", feraiseexcept(0));
    int raised = feraiseexcept(FE_DIVBYZERO);
    printf("raise: done or refused %d\n", raised == 0 ? fetestexcept(FE_DIVBYZERO) == FE_DIVBYZERO : fetestexcept(FE_DIVBYZERO) == 0);
    fexcept_t flag;
    int got = fegetexceptflag(&flag, FE_ALL_EXCEPT);
    printf("get flag %d, set it %d\n", got, fesetexceptflag(&flag, FE_ALL_EXCEPT));
    fenv_t env;
    int saved = fegetenv(&env);
    int held = feholdexcept(&env);
    printf("env %d %d %d\n", saved, held, feupdateenv(&env));
    feclearexcept(FE_ALL_EXCEPT);
    int trap = feenableexcept(FE_INVALID);
    printf("enable: done or refused %d\n", trap == -1 ? fegetexcept() == 0 : fegetexcept() == FE_INVALID);
    int disabled = fedisableexcept(FE_ALL_EXCEPT);
    printf("none enabled: %d %d\n", disabled >= 0, fegetexcept());
    return 0;
}
