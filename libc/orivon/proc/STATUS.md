# What a program sees of the computer

`tests/` is held to Linux by `bash libc/test.sh proc`. "Different" means the answer differs and a program goes on working.

| name | state | what a developer reads |
|---|---|---|
| `uname`, `gethostname` | different | Linux, release `6.8.0-orivon`, machine `wasm32`; the host name is the site's. |
| `sysinfo` | different | Memory is what the browser says of the device less what the program's family holds; uptime counts from the family's start; no swap. |
| `getloadavg`, `/proc/loadavg` | different | All three averages are the number of threads computing now. |
| `sysconf` | different | Answers as Linux; thread keys stop at 128 and streams at 1000; the caches are a typical processor's. |
| `get_phys_pages`, `get_avphys_pages`, `get_nprocs` | full | As Linux, from the memory and processors the browser tells. |
| `getauxval`, `sys/auxv.h` | different | Page size, ticks, ids, random bytes and program name; entries about ELF files answer ENOENT. |
| `gethostid` | different | `/etc/hostid`, or a number from `/etc/machine-id`: one for each site. |
| `localtime`, `mktime`, `tzset`, `TZ`, `tzname`, `timezone` | full | Local time of the computer's zone; `TZ` takes a zone name or a rule. |
| `/usr/share/zoneinfo` | different | Made from the browser's zone data, 1970 to 2037; earlier times use the 1970 offset; places in `zone.tab` are zero. |
| `/proc/self`, `/proc/<pid>`, `task`, `thread-self` | different | The family's programs only, with Linux's layout; figures a browser cannot measure read 0. |
| `/proc/<pid>/fd`, `fdinfo`, `exe`, `cwd`, `root` | full | Links that open and follow as on Linux; names read `pipe:[N]`, `socket:[N]`, `(deleted)`. |
| `/proc/<pid>/maps`, `smaps_rollup` | limit | Shared mappings show their file, offset and permissions; private file mappings are part of the heap, the stack is taken as 8 MiB. |
| `/proc/<pid>/io`, `wchan`, `auxv`, `ns` | different | Byte counts are 0; namespaces are one fixed set. |
| `/proc/cpuinfo`, `meminfo`, `stat`, `uptime`, `version` | different | A virtual processor for each core the browser reports; processor time is the family's own. |
| `/proc/mounts`, `filesystems`, `partitions`, `swaps`, `devices` | different | The site's files, proc, sysfs, the devices and `/dev/shm`. |
| `/proc/sys` | different | The settings programs read before sizing something; none can be written. |
| `/proc/net` | different | The family's own sockets; counters are 0; `route` has one entry for the card. |
| `/sys/class/net`, `devices/system`, `fs/cgroup` | different | `lo` and `eth0` with made-up hardware addresses; processors and caches; no control group limit. |
| `/etc/passwd`, `group`, `hosts`, `services`, `protocols`, `os-release` | different | Made where the site ships none; `os-release` says Orivon; writing is EACCES, as for an ordinary user. |
| `/etc/shadow` | full | EACCES. |
| `/etc/resolv.conf` | different | Names `127.0.0.53` where the browser resolves every record type; else no server, and names are resolved by the computer. |
| `/etc/machine-id` | different | One for each site and person, never the computer's. |
| `/etc/ssl` certificates | full | Node's root certificates. |
| `/usr/share/terminfo` | different | `xterm-256color`, `xterm`, `vt100`, `dumb`, `linux`, `screen`, `tmux-256color` only. |
| `/var/log`, `/var/tmp`, `/run` | full | There, and a program may write in them. |
| `/proc/<pid>/stat` state | full | The first thread's state, as on Linux; each thread its own under `task/`. |
| `/proc/<pid>/fdinfo` of inotify | full | A line for each watch with its number and mask. |
| `/proc/locks` | full | The family's record, OFD and `flock` locks, a line each as Linux writes them; other programs' locks are not listed. |
| `/sys/devices/system/cpu`, `node`, `memory`, `/sys/block`, `/sys/dev` | different | The processors and memory the page can tell, in 128 MiB blocks all online; no block devices. |
| `/proc/vmstat`, `/proc/<pid>/smaps`, `/proc/slabinfo` | different | Sizes are the program's memory as a whole; `slabinfo` is refused as to an ordinary user. |
| `lscpu`, `lsblk`, `lsmem`, `lslocks`, `free`, `uptime`, `ps`, `top`, `pgrep`, `vmstat`, `pmap` | full | util-linux and procps-ng built unpatched run as for an ordinary user. |
| `pmap` built with data below 0x8000 | limit | procps refuses its own table there: link with `-Wl,--global-base=65536`. |
| `/proc/PID/comm` of a script | full | The script's name, so `ps`, `pgrep`, `pkill` and `killall` find it. |
