#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond, what) do { int ok_ = (cond); if (!ok_) failures++; \
	printf("%s %s\n", ok_ ? "ok  " : "FAIL", what); fflush(stdout); } while (0)
#define DONE() do { printf(failures ? "RESULT FAIL %d\n" : "RESULT PASS\n", failures); return failures != 0; } while (0)
