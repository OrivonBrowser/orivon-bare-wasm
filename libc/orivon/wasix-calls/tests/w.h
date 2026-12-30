// Every WASI and WASIX import, declared as the module imports it (i = i32, I = i64), and the helpers the tests of this folder share.
// A test calls w_<name> with plain numbers, so it can pass a wrong pointer, length or descriptor the C library never would. CHK prints
// only what is wrong: a test that runs to the end prints "done" and nothing else.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <wasi/api.h>
__attribute__((import_module("wasi_snapshot_preview1"), import_name("args_get"))) int32_t w_args_get (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("args_sizes_get"))) int32_t w_args_sizes_get (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("environ_get"))) int32_t w_environ_get (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("environ_sizes_get"))) int32_t w_environ_sizes_get (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("clock_res_get"))) int32_t w_clock_res_get (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("clock_time_get"))) int32_t w_clock_time_get (int32_t, int64_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_advise"))) int32_t w_fd_advise (int32_t, int64_t, int64_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_allocate"))) int32_t w_fd_allocate (int32_t, int64_t, int64_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_close"))) int32_t w_fd_close (int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_datasync"))) int32_t w_fd_datasync (int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_fdstat_get"))) int32_t w_fd_fdstat_get (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_fdstat_set_flags"))) int32_t w_fd_fdstat_set_flags (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_fdstat_set_rights"))) int32_t w_fd_fdstat_set_rights (int32_t, int64_t, int64_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_filestat_get"))) int32_t w_fd_filestat_get (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_filestat_set_size"))) int32_t w_fd_filestat_set_size (int32_t, int64_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_filestat_set_times"))) int32_t w_fd_filestat_set_times (int32_t, int64_t, int64_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_pread"))) int32_t w_fd_pread (int32_t, int32_t, int32_t, int64_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_prestat_get"))) int32_t w_fd_prestat_get (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_prestat_dir_name"))) int32_t w_fd_prestat_dir_name (int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_pwrite"))) int32_t w_fd_pwrite (int32_t, int32_t, int32_t, int64_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_read"))) int32_t w_fd_read (int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_readdir"))) int32_t w_fd_readdir (int32_t, int32_t, int32_t, int64_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_renumber"))) int32_t w_fd_renumber (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_seek"))) int32_t w_fd_seek (int32_t, int64_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_sync"))) int32_t w_fd_sync (int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_tell"))) int32_t w_fd_tell (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("fd_write"))) int32_t w_fd_write (int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("path_create_directory"))) int32_t w_path_create_directory (int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("path_filestat_get"))) int32_t w_path_filestat_get (int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("path_filestat_set_times"))) int32_t w_path_filestat_set_times (int32_t, int32_t, int32_t, int32_t, int64_t, int64_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("path_link"))) int32_t w_path_link (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("path_open"))) int32_t w_path_open (int32_t, int32_t, int32_t, int32_t, int32_t, int64_t, int64_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("path_readlink"))) int32_t w_path_readlink (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("path_remove_directory"))) int32_t w_path_remove_directory (int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("path_rename"))) int32_t w_path_rename (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("path_symlink"))) int32_t w_path_symlink (int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("path_unlink_file"))) int32_t w_path_unlink_file (int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("poll_oneoff"))) int32_t w_poll_oneoff (int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("proc_exit"))) void w_proc_exit (int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("proc_raise"))) int32_t w_proc_raise (int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("sched_yield"))) int32_t w_sched_yield (void);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("random_get"))) int32_t w_random_get (int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("sock_accept"))) int32_t w_sock_accept (int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("sock_recv"))) int32_t w_sock_recv (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("sock_send"))) int32_t w_sock_send (int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasi_snapshot_preview1"), import_name("sock_shutdown"))) int32_t w_sock_shutdown (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("clock_time_set"))) int32_t w_clock_time_set (int32_t, int64_t);
__attribute__((import_module("wasix_32v1"), import_name("fd_dup"))) int32_t w_fd_dup (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("fd_dup2"))) int32_t w_fd_dup2 (int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("fd_event"))) int32_t w_fd_event (int64_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("fd_pipe"))) int32_t w_fd_pipe (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("tty_get"))) int32_t w_tty_get (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("tty_set"))) int32_t w_tty_set (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("getcwd"))) int32_t w_getcwd (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("chdir"))) int32_t w_chdir (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("callback_signal"))) void w_callback_signal (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("thread_spawn_v2"))) int32_t w_thread_spawn_v2 (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("thread_sleep"))) int32_t w_thread_sleep (int64_t);
__attribute__((import_module("wasix_32v1"), import_name("thread_id"))) int32_t w_thread_id (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("thread_join"))) int32_t w_thread_join (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("thread_parallelism"))) int32_t w_thread_parallelism (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("thread_signal"))) int32_t w_thread_signal (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("futex_wait"))) int32_t w_futex_wait (int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("futex_wake"))) int32_t w_futex_wake (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("futex_wake_all"))) int32_t w_futex_wake_all (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("thread_exit"))) void w_thread_exit (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("stack_checkpoint"))) int32_t w_stack_checkpoint (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("stack_restore"))) void w_stack_restore (int32_t, int64_t);
__attribute__((import_module("wasix_32v1"), import_name("path_open2"))) int32_t w_path_open2 (int32_t, int32_t, int32_t, int32_t, int32_t, int64_t, int64_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("fd_fdflags_get"))) int32_t w_fd_fdflags_get (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("fd_fdflags_set"))) int32_t w_fd_fdflags_set (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_raise_interval"))) int32_t w_proc_raise_interval (int32_t, int64_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_fork"))) int32_t w_proc_fork (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_fork_env"))) int32_t w_proc_fork_env (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_exit2"))) void w_proc_exit2 (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_exec"))) void w_proc_exec (int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_exec2"))) void w_proc_exec2 (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_exec3"))) int32_t w_proc_exec3 (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_exec4"))) int32_t w_proc_exec4 (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_spawn"))) int32_t w_proc_spawn (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_spawn2"))) int32_t w_proc_spawn2 (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_spawn3"))) int32_t w_proc_spawn3 (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_id"))) int32_t w_proc_id (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_parent"))) int32_t w_proc_parent (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_join"))) int32_t w_proc_join (int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_signal"))) int32_t w_proc_signal (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_signals_get"))) int32_t w_proc_signals_get (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_signals_sizes_get"))) int32_t w_proc_signals_sizes_get (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("proc_snapshot"))) int32_t w_proc_snapshot (void);
__attribute__((import_module("wasix_32v1"), import_name("port_bridge"))) int32_t w_port_bridge (int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("port_unbridge"))) int32_t w_port_unbridge (void);
__attribute__((import_module("wasix_32v1"), import_name("port_dhcp_acquire"))) int32_t w_port_dhcp_acquire (void);
__attribute__((import_module("wasix_32v1"), import_name("port_addr_add"))) int32_t w_port_addr_add (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("port_addr_remove"))) int32_t w_port_addr_remove (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("port_addr_clear"))) int32_t w_port_addr_clear (void);
__attribute__((import_module("wasix_32v1"), import_name("port_mac"))) int32_t w_port_mac (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("port_addr_list"))) int32_t w_port_addr_list (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("port_gateway_set"))) int32_t w_port_gateway_set (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("port_route_add"))) int32_t w_port_route_add (int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("port_route_remove"))) int32_t w_port_route_remove (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("port_route_clear"))) int32_t w_port_route_clear (void);
__attribute__((import_module("wasix_32v1"), import_name("port_route_list"))) int32_t w_port_route_list (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_status"))) int32_t w_sock_status (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_addr_local"))) int32_t w_sock_addr_local (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_addr_peer"))) int32_t w_sock_addr_peer (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_open"))) int32_t w_sock_open (int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_pair"))) int32_t w_sock_pair (int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_set_opt_flag"))) int32_t w_sock_set_opt_flag (int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_get_opt_flag"))) int32_t w_sock_get_opt_flag (int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_set_opt_time"))) int32_t w_sock_set_opt_time (int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_get_opt_time"))) int32_t w_sock_get_opt_time (int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_set_opt_size"))) int32_t w_sock_set_opt_size (int32_t, int32_t, int64_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_get_opt_size"))) int32_t w_sock_get_opt_size (int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_join_multicast_v4"))) int32_t w_sock_join_multicast_v4 (int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_leave_multicast_v4"))) int32_t w_sock_leave_multicast_v4 (int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_join_multicast_v6"))) int32_t w_sock_join_multicast_v6 (int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_leave_multicast_v6"))) int32_t w_sock_leave_multicast_v6 (int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_bind"))) int32_t w_sock_bind (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_listen"))) int32_t w_sock_listen (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_accept_v2"))) int32_t w_sock_accept_v2 (int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_connect"))) int32_t w_sock_connect (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_recv_from"))) int32_t w_sock_recv_from (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_send_to"))) int32_t w_sock_send_to (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("sock_send_file"))) int32_t w_sock_send_file (int32_t, int32_t, int64_t, int64_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("resolve"))) int32_t w_resolve (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("epoll_create"))) int32_t w_epoll_create (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("epoll_ctl"))) int32_t w_epoll_ctl (int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("epoll_wait"))) int32_t w_epoll_wait (int32_t, int32_t, int32_t, int64_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("dl_invalid_handle"))) int32_t w_dl_invalid_handle (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("dlopen"))) int32_t w_dlopen (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("dlsym"))) int32_t w_dlsym (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("call_dynamic"))) int32_t w_call_dynamic (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("closure_prepare"))) int32_t w_closure_prepare (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("closure_allocate"))) int32_t w_closure_allocate (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("closure_free"))) int32_t w_closure_free (int32_t);
__attribute__((import_module("wasix_32v1"), import_name("reflect_signature"))) int32_t w_reflect_signature (int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("context_create"))) int32_t w_context_create (int32_t, int32_t);
__attribute__((import_module("wasix_32v1"), import_name("context_switch"))) int32_t w_context_switch (int64_t);
__attribute__((import_module("wasix_32v1"), import_name("context_destroy"))) int32_t w_context_destroy (int64_t);

#define P(x) ((int32_t)(uintptr_t)(x))
static int checks_bad;
static const char *ename (int e) { static char b[4][16]; static int k; char *o = b[k++ & 3]; snprintf(o, 16, "%d", e); return o; }
#define CHK(label, got, want) do { long long g_ = (long long)(got), w_ = (long long)(want); if (g_ != w_) { printf("bad %s: got %lld want %lld\n", label, g_, w_); checks_bad++; } } while (0)
// A pointer the module may not touch: WASIX names it "memory violation" (78), WASI "bad address" (21).
#define CHKF(label, got) do { int g_ = (got); if (g_ != 21 && g_ != 78) { printf("bad %s: got %d want fault\n", label, g_); checks_bad++; } } while (0)
#define CHKT(label, cond) do { if (!(cond)) { printf("bad %s\n", label); checks_bad++; } } while (0)
#define ERR(n) __WASI_ERRNO_##n
static uint32_t mem_end (void) { return (uint32_t)__builtin_wasm_memory_size(0) * 65536u; }
#define BADP ((int32_t)mem_end())
#define BADP2 ((int32_t)0xfffffff0u)
static void done (void) { printf("done\n"); fflush(stdout); }
// One vector made in place, for a call inside CHK, whose commas a macro would split.
static __wasi_ciovec_t *cv (const void *p, uint32_t n) { static __wasi_ciovec_t v[4]; static int k; __wasi_ciovec_t *o = &v[k++ & 3]; o->buf = p; o->buf_len = n; return o; }
static __wasi_iovec_t *iv (void *p, uint32_t n) { static __wasi_iovec_t v[4]; static int k; __wasi_iovec_t *o = &v[k++ & 3]; o->buf = p; o->buf_len = n; return o; }
static uint32_t scrap;
