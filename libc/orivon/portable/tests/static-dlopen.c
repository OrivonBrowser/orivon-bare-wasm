// flags: -rdynamic
// wasm: -Wl,--export-dynamic
// The build with exceptions is linked statically: dlopen() of a library answers NULL and dlerror() says why, and
// dlsym() finds what the program itself exports, by name.
// covers: f:dlclose f:dlerror f:dlsym
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

int exported_number = 41;
int exported_add(int a) { return a + exported_number; }
static int hidden(void) { return 1; }

int main(void) {
    void *library = dlopen("liborivon-nothing.so", RTLD_NOW);
    const char *why = dlerror();
    printf("library: %d, says why %d, once %d\n", library != 0, why != 0 && why[0] != 0, dlerror() == 0);
    int (*add)(int) = (int (*)(int))dlsym(RTLD_DEFAULT, "exported_add");
    printf("function: %d\n", add ? add(1) : -1);
    printf("same pointer: %d\n", add == exported_add);
    int *number = dlsym(RTLD_DEFAULT, "exported_number");
    printf("data: %d, same %d\n", number ? *number : -1, number == &exported_number);
    void *self = dlopen(NULL, RTLD_NOW);
    printf("self: %d, finds %d\n", self != 0, self && dlsym(self, "exported_add") == (void *)exported_add);
    printf("close: %d\n", self ? dlclose(self) : -1);
    int missing = dlsym(RTLD_DEFAULT, "orivon_no_such") == 0;
    printf("missing: %d, says why %d\n", missing, dlerror() != 0);
    return hidden() - 1;
}
