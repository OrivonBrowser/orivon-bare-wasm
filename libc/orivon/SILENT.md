# What answered success and did less

Places where a program went on with a wrong answer, or without a protection it counted on, and what it sees now.
"once" means one line on the console the first time.

| place | a program that relies on it | now |
|---|---|---|
| `mmap(MAP_SHARED)` that cannot be shared, in a program with `fork` | A child or another program sees its changes. | Fails with `ENOMEM` and a line that says what to build in. A read-only file mapping is still a copy, once. |
| `mmap(MAP_SHARED)` at a fixed address or with `MAP_32BIT` | Two views, or two programs, see each other's writes. | The same rule as above. |
| `shm_open` mapped by a library in a program without `fork` that did not start with shared memory | Another program sees the object's bytes. | Fails with `ENOMEM` and a line. |
| `dynamic_cast`, `typeid`, `catch`, `std::any` across shared libraries | The answer Linux gives for one copy of a type. | As on Linux: types are told apart by name. |
| `mprotect` that takes access away | A guard page or write barrier faults. | Nothing faults. Said once. |
| `mlock`, `mlock2`, `mlockall` | A secret is never written to swap. | Succeeds, nothing is locked. Said once. |
| `shmat(SHM_RDONLY)` | A stray write faults. | The write lands. Said once. |
| `bind` to one address of the computer | Other networks do not reach the server. | It is open on every address. Said once for each port. |
| `setrlimit(RLIMIT_AS`, `RLIMIT_DATA)` | A runaway is refused memory. | Kept, not enforced. Said once. |
| `SO_TIMESTAMP`, `SO_TIMESTAMPNS`, `SO_TIMESTAMPING` | Messages carry their times. | None do. Said once. |
| `--spill-pointers` in a program with libraries and `fork` | A collector finds what it still uses. | The pass runs before asyncify. |

A first shared mapping could be shared if every program with `fork` started with the arena. Measured in Node on a small
program: a build with `fork` alone starts 60 ms later and computes about a quarter slower; with libraries too it starts
300 ms later and takes 50 MB more. So it is not: the call fails and names what to build in.

## Known and not mended

| place | what a program sees |
|---|---|
| Rust `std::process` with a piped stdin | The child never sees the end of input: WASIX Rust's own pipes. |
| `tokio::signal` | The future never fires: tokio's WASI signal driver is not woken. |
| A signal or `alarm` to a thread that only computes | It waits for a system call, unless `ORIVON_PREEMPT=1`. Nothing says so. |
| inotify after `chmod` or `chown` | No event. |
| UDP to a port of the computer where nothing listens | No `ECONNREFUSED`: the send succeeds and no answer comes. |
| Symbolic links made on the disk behind the Node runner | Followed even with `O_NOFOLLOW`; a page has no such maker. |
| `mmap` or `mprotect` with `PROT_NONE` on a new mapping | No fault; `mmap` says nothing, as reservations are common. |
