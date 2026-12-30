// Linked before everything else in a Rust program. In the C headers SIG_IGN is the address of a function, since 1 is an
// address of a function too; in the libc crate it is the number 1, a constant. So this function is made the first of the
// table of functions, where 1 is its address.
extern void __SIG_IGN(int);
__attribute__((used, retain, section("first"))) static void (*const first)(int) = __SIG_IGN;
