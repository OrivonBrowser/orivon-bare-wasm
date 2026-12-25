# measured: what the same programs see on Linux and on the host

Each pair is one program's output, on this computer's Linux (`*.linux.txt`) and built with this library and run on the
host (`*.host.txt`). They are records, not tests: nothing compares them.

| Files | What the program asks |
|---|---|
| `sem.*.txt` | 96 behaviours a program relies on, one a line, `ok` or `NO` |
| `opt.*.txt` | Every socket option, `fcntl`, open and `mmap` flag, clock, family, signal flag and `ioctl` the headers name |
| `cancel.txt` | `pthread_cancel` of a thread that sleeps, that waits on a condition, and that tests for cancellation |

`lockf` and passing a descriptor are asked with the real calls on both sides.

## What the host does not do yet, from these

| Behaviour | What a program sees |
|---|---|
| `/usr/share/fonts`, `/bin/sh`, `/usr/bin/env` | Absent. |
| Faults | Address 0 is ordinary memory: no `SIGSEGV`. |
| Word size | Pointers and `long` are 32 bits. |
| `SO_INCOMING_CPU`, `UDP_ENCAP` | Setting them fails with `ENOPROTOOPT`. |
| `TCP_ZEROCOPY_RECEIVE` | Reading it fails with `EINVAL`. |
| `AF_VSOCK` | `EAFNOSUPPORT`: there is no virtual machine to reach. |
| `SIOCGIFBR` | `ENOPKG`, as on a Linux with no bridge module. |
| `SO_DEBUG` | Setting it is `EACCES`, as for an ordinary user. |
