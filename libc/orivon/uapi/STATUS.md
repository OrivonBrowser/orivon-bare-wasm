# The kernel's headers

`include/` holds Linux's headers for programs, from the kernel's user-space API (each keeps its licence line; they carry
the system call note). Where the kernel's numbers or structures differ from this C library's, the file includes the
library's header instead. There is no `linux/compiler.h` and nothing internal to the kernel.

| name | state | what a developer reads |
|---|---|---|
| `linux/capability.h`, `loop.h`, `fb.h`, `hdreg.h`, `i2c.h`, `if_tun.h`, `netfilter_ipv4.h`, `tls.h`, `filter.h`, `if_ether.h`, `input.h` and the other kernel headers | full | As on Linux. No device behind them is here, so their ioctls answer `ENOTTY` or the errno of an absent device. |
| `linux/videodev2.h`, `perf_event.h`, `can.h`, `vm_sockets.h`, `userfaultfd.h` and others of devices and protocols | full | As on Linux. No device or protocol stands behind them, so opening one answers as a Linux built without it does. |
| `sys/pidfd.h` | full | `pidfd_open`, `pidfd_getfd` and `pidfd_send_signal` as glibc declares them. |
| `linux/mman.h`, `linux/memfd.h`, `linux/prctl.h` | full | A program that includes one compiles. |
