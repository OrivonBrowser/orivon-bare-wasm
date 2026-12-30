# The names glibc's headers have and musl's do not

| name | state | what a program sees |
|---|---|---|
| `pthread_mutex_clocklock`, `pthread_rwlock_clockrdlock`, `pthread_rwlock_clockwrlock`, `pthread_clockjoin_np`, `sem_clockwait` | full | By `CLOCK_REALTIME` and `CLOCK_MONOTONIC`; another clock is `EINVAL`. |
| `PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP` and its kin, `PTHREAD_MUTEX_*_NP` | full | As on Linux. |
| `strerrorname_np`, `strerrordesc_np`, `sigabbrev_np`, `sigdescr_np`, `strndupa`, `memfrob`, `strfry` | full | The error's name goes by the constant, whose number is not Linux's. |
| `random_r`, `drand48_r` and their kin, `ecvt_r`, `fcvt_r`, `strfromd`, `on_exit`, `getpt`, `getcpu`, `getdate_r` | full | The numbers glibc gives for a seed. |
| `getpwent_r`, `getgrent_r`, `getspent_r`, `getservent_r`, `getprotoent_r`, `getnetent_r`, `gethostent_r` and the reads from a file | full | A buffer too small is `ERANGE` and leaves the walk where it was. |
| `ns_name_*`, `ns_samename`, `ns_parse_ttl`, `res_hnok`, `b64_ntop`, `inet_net_pton` and their kin | full | No `ns_sprintrr`. |
| `nextup`, `canonicalize`, `totalorder`, `getpayload`, `fmaximum`, `issignaling`, `iszero` and the rest C23 adds to `<math.h>` | partial | Not `fromfp`, nor the calls that round to a narrower type (`fadd`, `dmull`). |
| `argz.h`, `envz.h`, `fstab.h`, `ieee754.h`, `mcheck.h`, `stdbit.h`, `termio.h`, `sys/single_threaded.h` | full | `mcheck` and `mtrace` do nothing, as in glibc without its library for them. |
| `glob`: `GLOB_BRACE`, `GLOB_NOMAGIC`, `GLOB_ONLYDIR`, `GLOB_ALTDIRFUNC`; `fnmatch`: `FNM_EXTMATCH`; `nftw`: `FTW_ACTIONRETVAL` | full | As on Linux. |
| `posix_spawn_file_actions_addclosefrom_np` | full | Closes what this program has open at the call and what the actions before it opened. |
| `setlocale` of `LC_PAPER` to `LC_IDENTIFICATION` | different | The name is kept; nothing reads it. |
| `strtol_l`, `wcstod_l`, `strptime_l` and their kin, `roundeven` | full | Every locale reads as C's does. The `_l` readers are declared in C alone: the C++ library has its own. |
| `inet6_opt_*`, `inet6_rth_*` | full | As RFC 3542 has them; of routing headers, type 0. |
| `getrpcent`, `getaddrinfo_a`, `rcmd`, `register_printf_function`, `dlmopen`, `fcloseall`, `clog10`, `j0l` | limit | Not declared: a program that calls them does not compile. |
