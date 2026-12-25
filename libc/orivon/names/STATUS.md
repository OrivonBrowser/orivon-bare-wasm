# Names: functions of the library alone

| name | state | what a program sees |
|---|---|---|
| err, errx, warn, warnx, verr, verrx, vwarn, vwarnx | full | As on Linux. |
| qsort_r | full | As on Linux. |
| bind_textdomain_codeset | full | UTF-8 is the one codeset; another is refused with EINVAL. |
| gets | full | As on Linux. |
| catopen, catgets, catclose | full | Reads catalogues made by gencat, of glibc or musl. |
| wordexp, wordfree | full | Expands words like a POSIX shell, including arithmetic. |
| wordexp command substitution | different | Needs a program at /bin/sh; without one wordexp answers WRDE_CMDSUB. |
| setmntent, getmntent, getmntent_r, addmntent, endmntent, hasmntopt | full | As on Linux, over the files the program names. |
| getdtablesize, ulimit | full | As on Linux. |
| getlogin, getlogin_r, cuserid | different | Answer the user's own name; on Linux they answer NULL without a login terminal. |
| getusershell, setusershell, endusershell | full | Reads /etc/shells, else lists /bin/sh and /bin/csh. |
| getpwnam, getpwuid, getgrnam, getgrgid, getgrouplist, getpwent, getgrent | full | Without /etc/passwd and /etc/group: the user, root and nobody. |
| utmp.h and utmpx.h functions | full | Read and write the file named; none exists, so there are no entries. |
| getservent, setservent, endservent, getservbyname, getservbyport, getservbyport_r | full | Reads /etc/services, else a built-in list of registered services. |
| gethostent, sethostent, endhostent | full | Lists /etc/hosts, else localhost. |
| getnetent, setnetent, endnetent, getnetbyname, getnetbyaddr | full | Reads /etc/networks; without it there are no networks. |
| herror | full | As on Linux. |
| ether_aton, ether_ntoa and _r forms, ether_line, ether_hostton, ether_ntohost | different | Addresses and lines convert as on Linux; the name calls read /etc/ethers, which a site does not have by default. |
| inet_lnaof, inet_makeaddr, inet_netof, inet_network | full | As on Linux. |
| res_query, res_search, res_querydomain, res_send for A and AAAA | full | Answered by the host's own resolver, as a real DNS message. |
| res_query for PTR | limit | Asked of the browser's resolver where it has `net.resolve`; else only names in /etc/hosts. |
| res_query, res_search, res_querydomain, res_send for MX, TXT, SRV, NS and other types | different | Where the browser resolves it: the answer section alone, by a name server at 127.0.0.53; else no record. |
| Programs with a resolver of their own (c-ares, dig) | limit | Ask 127.0.0.53 over UDP or TCP, EDNS included, where the browser has `net.resolve`. |
| res_init, res_ninit, res_nquery and the other res_n forms | different | The state passed in is not consulted: every query uses the same resolver. |
| res_mkquery, dn_comp, dn_expand, dn_skipname, ns_* parsing | full | As on Linux. |
| isastream | full | As on Linux: nothing is a stream. |
| fattach, fdetach | different | Absent, as on Linux with glibc. |
| valloc, memalign, pvalloc | full | As on Linux, with pages of 64 KiB. |
| syslog | full | Goes to /dev/log; with no listener, to the page console. |
| mntent.h, resolv.h, wordexp.h, ulimit.h, utmp.h, utmpx.h, lastlog.h, sys/syslog.h, sys/sysmacros.h, sys/termios.h, netinet/ether.h | full | Present. |
| scsi/*.h, sys/cachectl.h, sys/kd.h, sys/vt.h, sys/mtio.h, sys/soundcard.h | different | Present; there is no such device, so opening one fails. |
| sys/user.h, sys/procfs.h | different | Present without register structures: there are no registers to read. |
| linux/limits.h, types.h, version.h, fs.h, if.h, if_link.h, rtnetlink.h, netlink.h, sockios.h, errqueue.h, futex.h, random.h, magic.h, ioctl.h, asm/types.h | different | The constants and structures programs include them for; not the whole kernel headers. |
| linux/tcp.h | different | Gives what netinet/tcp.h gives; struct tcp_info is the socket layer's. |
| endian.h, byteswap.h, sys/queue.h, sys/cdefs.h | full | Present. |
| error, error_at_line | full | As on Linux. |
| fts_open family | different | Never changes the working folder, as if FTS_NOCHDIR were always given. |
| obstack | full | As on Linux. |
| argp_parse | different | Parses as GNU does; the layout of --help differs, and help_filter and argp_domain are ignored. |
| backtrace, backtrace_symbols | different | Answer 0 frames. |
| `strftime`, `wcsftime`: a lone `%`, an unknown conversion | full | Written as they stand, as glibc does; `date` prints them. |
| `strptime` `%Z` | full | Passes over a zone name, so `date -d` reads back what `date` printed. |

## Needs orivon

- `orivon.net.resolve({ hostname, type })` (records with their data, any type, PTR included): MX, SRV, TXT, NS and reverse lookups through the browser's resolver. Without it no name server answers, and `res_query` for those types finds nothing.

## The host call

Number 0x4f01: a `syslog` line (address, length, severity) for the page console. It is not a Linux number.

## Not checked

The Open POSIX and libc-test suites were not run. A listener at /dev/log was not tried. Command substitution was run by hand with a stand-in shell.

## Names of musl 1.2.4 that the library still lacks

| area that has them | names |
|---|---|
| base | getresgid |
| base, ipc | fork |
| base, meta | getresuid |
| events | fanotify_init, fanotify_mark, inotify_add_watch, inotify_init, inotify_init1, inotify_rm_watch, ppoll, signalfd |
| files | acct, aio_cancel, aio_error, aio_fsync, aio_read, aio_return, aio_suspend, aio_write, chroot, copy_file_range, eaccess, euidaccess, fchdir, ftw, get_current_dir_name, getdents, lio_listio, memfd_create, mkfifo, mkfifoat, mknod, mknodat, name_to_handle_at, open_by_handle_at, pivot_root, quotactl, readahead, readdir_r, splice, swapoff, swapon, sync, sync_file_range, syncfs, tee, tempnam, tmpnam, umount, umount2, vmsplice |
| files, meta | mount |
| files, modules | mmap |
| ipc | ftok, mq_close, mq_getattr, mq_notify, mq_open, mq_receive, mq_send, mq_setattr, mq_timedreceive, mq_timedsend, mq_unlink, msgctl, msgget, msgrcv, msgsnd, semctl, semget, semop, semtimedop |
| jobs | adjtime, adjtimex, arch_prctl, clock_adjtime, clone, daemon, delete_module, init_module, ioperm, iopl, klogctl, membarrier, nice, personality, prlimit, process_vm_readv, process_vm_writev, pthread_getaffinity_np, pthread_getname_np, pthread_setaffinity_np, ptrace, reboot, sched_getparam, sched_getscheduler, sched_rr_get_interval, sched_setaffinity, sched_setparam, sched_setscheduler, setdomainname, sethostname, setns, settimeofday, stime, unshare, vhangup, waitid |
| jobs, modules | vfork |
| meta | capget, capset, futimes, issetugid, lchmod, lutimes, setfsuid, setresuid, setreuid |
| modules | brk, dl_iterate_phdr, dlclose, dlerror, dlinfo, dlopen, longjmp, mlock2, munlockall, remap_file_pages, setjmp |
| modules, shared | mincore, mprotect, mremap, munmap |
| named by no brief | dlsym, mlockall, setfsgid, setregid, setresgid, timerfd_create, timerfd_gettime, timerfd_settime |
| proc | getauxval |
| pty | ctermid, forkpty, grantpt, login_tty, openpty, posix_openpt, ptsname, ptsname_r, unlockpt |
| shared | msync, shmat, shmctl, shmdt, shmget |
| signals | clock_getcpuclockid, pause, pthread_attr_getschedparam, pthread_attr_getschedpolicy, pthread_condattr_getclock, timer_create, timer_delete, timer_getoverrun, timer_gettime, timer_settime |
| sockets | recvmmsg, sendmmsg, sockatmark |
| `addseverity` | full | Adds, changes and removes classes for `fmtmsg`, which refuses a class there is not. |
| `linux/aio_abi.h` | full | Compiles on its own; the `io_*` calls answer ENOSYS, as on a kernel without them. |
| `/etc/passwd`, `/etc/group` | different | A common system's accounts (daemon, bin, sys, tty, disk, mail, users, nobody and the rest) and the user, a member of its own group alone. |
