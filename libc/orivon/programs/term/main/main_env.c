// The compiler renames a main of no or two parameters and leaves one of three, argc, argv and envp, as `main`, which
// nothing then calls. This stands where the two-parameter one would and hands the third over, as crt1 does on Linux. It is
// not in libc.a, which is linked whole: a program's own main may be in a library of its own (gtest_main), and must win.
// scripts/wasm-ld names this archive last. `main` is called through a pointer so that the linker compares no types with
// the `main` of no parameters.
extern char **environ;
int main(int, char **, char **);

int __main_argc_argv(int argc, char **argv)
{
	int (*volatile three)(int, char **, char **) = main;
	return three(argc, argv, environ);
}
