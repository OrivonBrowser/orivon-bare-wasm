/* What the 1.51 port does not define and libuv's tests call: link-only answers of "not there", so that the rest of the
 * suite can run on the port as it is. Every test that reaches one fails or skips. */
#include <errno.h>
#include <uv.h>

char* if_indextoname(unsigned int i, char* b) { errno = ENOSYS; return 0; }
int uv_cpu_info(uv_cpu_info_t** c, int* n) { *c = 0; *n = 0; return UV_ENOSYS; }
int uv_exepath(char* b, size_t* s) { return UV_ENOSYS; }
void uv_free_interface_addresses(uv_interface_address_t* a, int n) {}
int uv_interface_addresses(uv_interface_address_t** a, int* n) { *a = 0; *n = 0; return UV_ENOSYS; }
uint64_t uv_get_available_memory(void) { return 0; }
uint64_t uv_get_constrained_memory(void) { return 0; }
uint64_t uv_get_free_memory(void) { return 0; }
uint64_t uv_get_total_memory(void) { return 0; }
void uv_loadavg(double a[3]) { a[0] = a[1] = a[2] = 0; }
int uv_resident_set_memory(size_t* r) { return UV_ENOSYS; }
int uv_uptime(double* u) { return UV_ENOSYS; }
