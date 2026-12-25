/* One program for each thing the port answers: every line that is wrong is named, and the last is PASS or FAIL. */
#include <stdio.h>
#include <string.h>
#include <uv.h>

static int failed;
#define CHECK(x) do { if (!(x)) { failed = 1; printf("not ok, line %d: %s\n", __LINE__, #x); } } while (0)
#define OK(x) do { int r_ = (x); if (r_ != 0) { failed = 1; printf("not ok, line %d: %s: %s\n", __LINE__, #x, uv_err_name(r_)); } } while (0)
#define VERDICT() (puts(failed ? "FAIL" : "PASS"), failed)
