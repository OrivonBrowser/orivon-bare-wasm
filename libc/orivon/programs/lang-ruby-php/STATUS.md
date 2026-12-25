# Ruby 3.4.7 and PHP 8.4.14, unpatched

Recipes: `../lang2/ruby.sh` and `../lang2/php.sh`. Both are built in the build with fork, from the tagged sources,
with `linux/filter.h` or `-U__wasm__` as each recipe says.

| program | builds | own tests on Linux (sandbox) | own tests here (23 December, each recipe built from nothing) |
|---|---|---|---|
| PHP (cli; pcntl, posix, sockets, sysv, shmop) | yes, no patch | with Zend: 8192 of 8254 | pcntl, posix, sockets, shmop, sysvshm, sapi/cli and ext/standard: 3319 pass, 60 fail; Zend not run whole |
| Ruby (static extensions) | yes, no patch | `btest` 2011 of 2011; chosen `test-all` files pass but `test_tcp` | see below |

What PHP's 60 are: error numbers (about 40), 32-bit inodes, tests that expect not to run in `/` (`open_basedir`, `//`
paths), a port under 1024, `getservbyname`, `cat -n`. `network/shutdown` failed with an earlier library and passes now.

Ruby, each file by itself on a loaded machine: whole and passing are string, integer, proc, dir, signal, marshal,
time, pack, addrinfo, ancdata, basicsocket, nonblock, socket, sockopt, unix, pty. Array, hash, thread and gc miss only
tests that run out of time. Fiber: 3 (`fork` inside a Fiber, many threads of fibers, an extension left out). Process: 6
(2 as on Linux here, `getpgid` of a parent that is no process, 2 `setrlimit` upwards, a signal while forking). IO: 5
(2 need an extension left out, `MSG_OOB`, CPU time of a wait, 1 time limit). `fiddle` files do not load: their helper
runs `ldd`. Zlib stops at `test_recursive_inflate`.

| name | state | what a developer reads |
|---|---|---|
| PHP: run, `fork`, `proc_open`, `shell_exec`, TCP server and client | full | As on Linux. |
| PHP: `max_execution_time` in a loop that calls nothing | different | The script is not stopped: a signal of a timer waits for the program's next call into the system. |
| PHP: errno numbers, `SIG_IGN` value, socket type numbers | different | The library's numbers, not Linux's: a script that writes 9 for EBADF sees 8. |
| PHP: `fileinode`, `lstat` inode on 32-bit integers | different | An inode can be larger than PHP's integer and shows as negative. |
| PHP: a file name that is not UTF-8 | different | Opening it answers `EINVAL`. |
| PHP: `getservbyname` | different | There is no `/etc/services`, so it answers false. |
| PHP: `IPV6_PKTINFO`, `SO_ATTACH_REUSEPORT_CBPF` | different | `ENOPROTOOPT`. |
| PHP: bind to a port under 1024 | different | Refused at `listen`, not at `bind`. |
| PHP: `pathconf` on a missing path | different | Answers the limit, as with musl on Linux. |
| PHP: `mail` through `cat -n` | different | The built-in `cat` has no `-n`. |
| Ruby: run, threads, fibers, enumerators, exceptions, `fork`, `spawn`, backticks, `popen`, pipes, signals, TCP, UNIX sockets, `PTY` | full | As on Linux. |
| Ruby: speed of code that calls a block from C (`map`, `each` of an `Enumerable`) | different | Each such call takes a `setjmp`, 10 to 30 microseconds here, more the deeper the stack. |
| Ruby: `fork` inside a `Fiber`, stopping itself, `Timeout.timeout` around a wait | full | As on Linux. |
| Ruby: `Process.getpgid` of the parent of the first program | different | `ESRCH`: programs outside the family are not seen. |
| Ruby: `Process.setrlimit` that raises a hard limit | different | `EPERM`, as for an ordinary user. |
| Ruby: CPU time of a program that waits | different | It counts the time the program has existed, so a wait looks busy. |
| Ruby: many threads, each with many fibers | different | A fiber can fail to get its stack and the program aborts. |
| Ruby: `send` with `MSG_OOB` | different | `ENOTSUP`: there is no out-of-band data. |
| Ruby: an extension that calls a function through another type, such as `zlib` inside its own block | different | Ends with SIGSEGV and names the remedy: `ORIVON_CALL_CASTS=1` in the environment. |
| Ruby: fiddle `dlopen`, native gems | different | The build with fork cannot load libraries. |

## Open
- `test_many_fibers_with_threads` aborts in `coroutine_initialize` (no stack); not looked into.
- `btest`'s `test_insns`, `test_ractor` and `test_thread` start many interpreters or threads and take over 240 s.
- Ruby's `test_tcp` expects a time out from 192.0.2.1; here it is refused at once. A name that does not answer gives `EIO`.
- A program over about 4 MB in one function (an interpreter's loop) that shares memory has its checks made as calls,
  which is slower. Ruby is one.
