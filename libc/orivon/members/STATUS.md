# What a newer browser adds

Host only: `src/shim/wasix/kernel/browser-members.ts` asks for each member. "Newer" means a browser with the drafted members; without one a
program sees what it saw before.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| Servers and UDP on `::` and `::1`, `IPV6_V6ONLY` | full | Newer browser: reached over IPv6, IPv4 peers named `::ffff:a.b.c.d`, the ports kept apart as on Linux. |
| the same, in an older browser | needs orivon | Such a server is reached over IPv4 only, and a datagram to an IPv6 address answers ENETUNREACH. |
| a computer without IPv6 | different | Binding `::1` answers EADDRNOTAVAIL or EAFNOSUPPORT; `::` serves IPv4. |
| `res_query`, `res_search`, `res_querydomain`, `res_send`, a resolver at 127.0.0.53 | different | Newer browser: any record type, the answer section alone, for hosts the site was granted. Older: A and AAAA. |
| `IPV6_JOIN_GROUP`, `MCAST_JOIN_GROUP` for IPv6 | different | A socket that speaks IPv6 joins with the udp.discovery grant; datagrams to a group leave by the default card. |
| `IP_TTL`, `IPV6_UNICAST_HOPS`, control data `IP_TTL` on UDP | full | Newer browser: the datagram leaves with it; older: with the computer's usual one. |
| `IP_MULTICAST_TTL`, `IPV6_MULTICAST_HOPS` | full | A datagram to a group carries it (1 unless set); whether one may be sent is the group support's question. |
| IPv4 datagrams from an IPv6 socket | different | `IPV6_UNICAST_HOPS` and `IP_TTL` set one value for both versions. |
| `getifaddrs`, `if_nameindex`, `SIOCGIFCONF`, netlink `RTM_GETADDR`, `/proc/net/dev`, `if_inet6`, `fib_trie`, `hostname -I` | different | The computer's addresses, where the site may listen on the network; all but loopback's are on one card, `eth0`. |
| `/proc/net/route` | different | One default route through `eth0`, no network routes. |
| `d_type` of `readdir` | full | As on Linux; a newer browser answers it without a look at each entry. |
| the top folder's listing | full | What is there, whoever made it (older browser: what the shim marked). |
| `rmdir` | full | ENOTEMPTY, ENOTDIR, ENOENT as on Linux. |
| Open files at once | full | As many as the browser holds (100,000 newer); EMFILE only when nothing can be put away. |
| `RLIMIT_NOFILE` | full | 1024 soft, 524288 hard, `ulimit -n` raises it. |
| Programs and threads of a family | limit | 64 and 512, or what `capabilities.resources` grants; then EAGAIN and one console line, naming the member where the browser knows it. |
| Shared memory of a family | limit | 256 MiB, or what is granted up to 1 GiB (older browser: 1 GiB); a mapped file counts what it holds. Then ENOMEM. |
| Programs past about 120 | limit | A browser tab holds about 122 programs, then ENOMEM, whatever is granted. |
| Threads past 800 | limit | Whatever is granted, EAGAIN and a console line at 800 threads, fewer on a computer under 8 GB: a tab with more can crash. |
| a shared mapping longer than the arena | different | A 1 GiB map of a small file works; the file can grow to about 950 MiB through it, beyond that memory and file disagree. |

## What a page really holds

Measured in Chromium 159 headless, 15 GB, the grant at 4,000 programs, 4,000 threads and 1 GiB:

- Programs: 122 spawned, then `posix_spawn` answers ENOMEM (the browser gives no further shared memory).
- Threads: 1,000 made and joined (8 GB of the tab at 1,400); between 1,250 and 1,400 the tab crashes and the program sees nothing. The
  kernel refuses at 800 (`kernel/family-resources.ts`), and lower where `navigator.deviceMemory` says the computer is small.
- What a waiting thread's Worker costs, measured in Chromium 159 as private memory of the tab: 3.4 MB, of which an empty Worker is 2.35,
  the guest's script 0.6, and the program's instance and stack the rest. The compiled module is shared between Workers. The script is
  minified already; the empty Worker is the floor, so half the cost cannot be had.
- Shared memory: 960 MiB in 64 MiB segments, then ENOMEM.
- A grown, untouched 1 GiB memory takes no physical memory (measured in Node: resident size unchanged). The kernel cannot see which pages a
  program touches, so anonymous memory and segments count whole; a mapped file counts the bytes it holds.

Which programs pass 256 MiB as they come, by their documented defaults and not measured here: none of PostgreSQL (`shared_buffers` 128 MB),
SQLite, Redis, RocksDB, LMDB with a map of 1 GiB. Multi-process servers that pass frames in shared memory may. PostgreSQL with
`shared_buffers` raised does.

## Dates and modes: how they should move to the disk (not built)

Today `utimes`, `chmod` and `stat().mode` live in the record files of `src/shim/fs/records.ts`, read by Node's `fs` and by
`kernel/meta/record.ts`. A newer browser has `orivon.fs.utimes`, `chmod` and `stat().mode` for the app's own files. One change, made in
`records.ts` (the kernel calls its functions), moves both sides at once.

- The disk holds: the permission bits, when they leave the owner read and write (and search, for a folder); the modification date; the access
  date, which it sets but does not report.
- Records keep: owner and group, extended attributes, set-id and sticky bits, modes the browser refuses, the access date (no `stat` answers
  it), sub-millisecond parts, birth and change times, and everything of a symbolic link.
- Writing: set the disk first, then drop from the record what the disk now says. A field the disk refused or rounded stays in the record,
  with the `mtimeMs` it was true of, so a later write by anyone makes it stale, as now.
- Reading: a field in the record wins over the disk's; otherwise the disk's. So old records keep their meaning with no migration, and each is
  emptied of a field the first time that field is set again. A record that only repeats the disk is deleted.
- Windows: the disk answers 0o666 whatever `chmod` set, so `chmod` there is followed by a `stat`, and the mode stays in the record when it
  differs.
- A picked folder has no dates or modes to set, and an older browser none at all: both stay as today, in records.
