# Event libraries, without a patch

libuv, libevent, libev and c-ares at pinned releases, built by the recipes in `../serve` and each run behind a server of
`servers/` that 200 clients hold at once (`servers.sh`). "Here" is the host; "Linux" is the same build's tests on the
computer that built it. Counts are of the tests that pass on Linux there.

| name | state | builds without a patch | its own tests | 200 clients |
|---|---|---|---|---|
| libuv 1.51.0 | different | yes | 411 of 420 | all answered |
| libevent 2.1.12 | full | yes, with the kit | 312 of 312, one with `ORIVON_CALL_CASTS=1`; two timing tests passed on retry | all answered |
| libev 4.33 | full | yes, with the kit | it has none | all answered, on epoll |
| c-ares 1.34.5 | different | yes | 600 of 603; one more test that counts sockets fails on a machine at load 45 | 200 lookups answered |

## What differs, and whether a user notices

| test | what differs | who notices |
|---|---|---|
| c-ares `BadLoopbackServerNoTimeouts` | a UDP datagram to a port nobody listens on is not answered by `ECONNREFUSED`: `orivon.net` reports no ICMP error | a resolver given a dead server waits its timeout instead of failing over at once |
| libuv `tcp_oob`, `poll_oob` | urgent data (`MSG_OOB`) is not carried | only programs that send urgent data: telnet, FTP's abort |
| libuv `udp_multicast_join` (skips) | no multicast | discovery protocols (mDNS, SSDP) |
| libuv `watcher_cross_stop` (skips) | the test finds the descriptor limit too low for it | a program holding thousands of sockets |
| libuv `tcp_write_in_a_row` | one byte written right after 10 MiB is not taken at once | nobody: the write completes a moment later |
| libuv `fs_fstat` | birth time has finer digits than change time | nobody |
| libuv `fs_write_alotof_bufs_with_offset` | a static program cannot find `pwritev` by `dlsym`, so libuv writes each of 54,321 buffers on its own, past the test's time limit | a little speed with very many buffers |
| libuv `dlerror` | the message does not name the file | nobody |

## What the builds found and mended

`POLL*` and `EPOLL*` had different numbers, so a program that passes one to the other (libuv does) never heard that a
connection was made (`events`). Also: one `epoll_wait` answered 64 events at most; a connection to a port that was bound
and not listening was accepted; two threads listening on one port with `SO_REUSEPORT` at once failed; `kill(pid, 4096)`
answered 0.
