# What the parts agree on

A change here is made by whoever merges, never by one part alone.

## C1. The extra host call

`(import "orivon_32v1" "syscall" (func (param i32 i64 i64 i64 i64 i64 i64) (result i64)))`, in C:

```c
__attribute__((import_module("orivon_32v1"), import_name("syscall")))
long long orivon_syscall(int number, long long a, long long b, long long c, long long d, long long e, long long f);
```

- **Number**: Linux's asm-generic table: `fcntl` 25, `flock` 32, `statfs` 43, `fstatfs` 44, `fallocate` 47, extended attributes 5 to 16 (`setxattr` 5, `lsetxattr` 6,
  `fsetxattr` 7, `getxattr` 8, `lgetxattr` 9, `fgetxattr` 10, `listxattr` 11, `llistxattr` 12, `flistxattr` 13, `removexattr` 14, `lremovexattr` 15, `fremovexattr` 16), `renameat2` 276.
- **Numbers of our own**, for what Linux has no call for: 10020 to 10024 (shared `mmap`), 10025 to 10029 (a file mapped shared in the program's own memory: mapped,
  moved, given back, `msync`, `mprotect`; only where the host answers bit 32 below), 10160 (the mode of what is about to be made), 0x4f20 to 0x4f28 (named
  semaphores, and waiting on a message queue).
- **What a host has** beside Linux's numbers: 1000000 answers the sum of a bit for each, and a host older than one answers `-ENOSYS` or no bit. 1 `intl` (C8), 2 `preempt`,
  4 `dl_modules`, `dl_address` and `dl_next`, 32 the numbers 10025 to 10029; 8 and 16 are taken. The table in the host's `src/shim/wasix/README.md` gives a new bit out, and
  none is used again for something else.
- **Arguments** are widened to 64 bits: a pointer or an unsigned value with zeros, an `int` with its sign. A 64-bit offset is one argument.
- **Paths**: a NUL-ended pointer, resolved as the C library's other path calls resolve them. `AT_FDCWD` is the sysroot's value (`fcntl.h`).
- **Structures and constants** are laid out as the sysroot's own headers lay them out. The ones it lacks are added to its headers with Linux's asm-generic values and,
  for structures, these fields in this order, naturally aligned:
  - `struct flock`: `short l_type; short l_whence; off_t l_start; off_t l_len; pid_t l_pid;` (`off_t` is 64 bits, so `l_start` is at 8, `l_len` at 16, `l_pid` at 24, size 32).
    `F_RDLCK` 0, `F_WRLCK` 1, `F_UNLCK` 2. Commands: `F_GETLK` 5, `F_SETLK` 6, `F_SETLKW` 7, `F_OFD_GETLK` 36, `F_OFD_SETLK` 37, `F_OFD_SETLKW` 38. `LOCK_SH` 1, `LOCK_EX` 2, `LOCK_NB` 4, `LOCK_UN` 8.
    **These are the numbers the host gets.** The headers number `F_GETLK`, `F_SETLK` and `F_SETLKW` 12, 13 and 14 (5 to 7 are taken there), and the C library turns them into 5, 6 and 7 on the way out.
  - `struct statfs`, eleven `unsigned long long` and one array: `f_type, f_bsize, f_blocks, f_bfree, f_bavail, f_files, f_ffree, f_fsid, f_namelen, f_frsize, f_flags, f_spare[4]` (size 120).
  - `fallocate` modes: `FALLOC_FL_KEEP_SIZE` 1, `FALLOC_FL_PUNCH_HOLE` 2. `renameat2` flags: `RENAME_NOREPLACE` 1, `RENAME_EXCHANGE` 2. `XATTR_CREATE` 1, `XATTR_REPLACE` 2.
- **Result**: 0 or more, or minus an errno **in the sysroot's numbering** (`errno.h`), which is not Linux's.
- An unknown number answers `-ENOSYS` and prints one line naming it, once for each program.

## C2. The worker backend

`backend.run(entry, args) -> Promise<BareWorker>`, `BareWorker` as the page's `contracts/bare.ts` has it.

## C3. File descriptor 3

The host gives the program one two-way stream at fd 3, made as `sock_pair` makes one. `fcntl(3, F_GETFL)` says `O_RDWR`. When the page's end closes, the program reads end of file.
When the program closes its end, or ends, the page's `readable` ends.
A program's folders are its preopens. This library has the host move them out of the program's sight, so its own descriptors start at 3 and none shares a number
with the stream. A library that looks for them from 3 upwards until the first `EBADF` (the published one) finds them at 3, 4 and 5: there the stream takes the number after
the folders are registered, so files go on opening by absolute and relative path with 3 taken, and `close(3)` gives the folder back. `libuv` and Bare must never take what
they find at 3 for a folder.

## C4. Who edits what

`deps.json`, `INTERFACES.md`, `README.md` and `scripts/` belong to whoever merges. Each part owns its own folders under `patches/`, `tests/`, `libc/` and `bare/`.

## C5. What the page's API gains

- `Datagram.ttl?: number` on the way out: the IP time to live of that one datagram. Not a setting of the socket: UDX sets the TTL, sends one packet and sets it back at once.
- `orivon.net.localAddresses(): Promise<readonly LookupAddress[]>`: this computer's own addresses, no card names, no hardware addresses, only for a site that holds `udp.bind.network`.

## C6. What "it works" means

One script each in `tests/`, printing PASS or FAIL as its last line, and seen to fail first.

| Step | Script | Passes when |
|---|---|---|
| M1 | `m1-print.sh` | `bare.wasm hello.js` prints |
| M2 | `m2-ipc.sh` | a message goes through `Bare.IPC` (fd 3) and back |
| M3 | `m3-addons.sh` | `udx-native` and `sodium-native` pass their own suites |
| M4 | `m4-corestore.sh` | a Corestore is written, closed and opened again, with no stand-in linked |
| M5 | `m5-replicate.sh` | two workers replicate a Hypercore over a private DHT |

## C7. What a site ships, and what the page is told

The site's folder `orivon-plugins/orivon-bare-wasm/` holds `bare.wasm`, one bundle for each worker (`<entry>.bundle`, the entry named by its path from the
app's root) and `THIRD-PARTY-NOTICES`. The page fetches no list of them: the plugin (`plugin/`) writes a module for the build that stands in for
`bare-sidecar` and holds it:

```json
{
  "program": { "url": "/orivon-plugins/orivon-bare-wasm/bare.wasm", "sha256": "<hex>" },
  "cwd": "/orivon/app/.orivon/install/app",
  "bare": "1.41.0",
  "workers": { "workers/main.js": { "url": "/orivon-plugins/orivon-bare-wasm/workers/main.js.bundle", "sha256": "<hex>" } }
}
```

A worker is started with `child_process.spawn(<program url>, [<cwd>/<entry>.bundle, ...args], { argv0: 'bare', cwd, env: { HOME: '/orivon/app', TMPDIR:
'/orivon/app/tmp', PWD: cwd }, stdio: [.., .., .., 'pipe'], inPage: { sha256, files: [{ path: <cwd>/<entry>.bundle, url, sha256 }] } })`. The host checks
every hash before anything runs, shows the bundle read-only where the entry is, so the worker's own `argv.slice(2)` is what the app passed and it finds
the app's packed files by its own path. `plugin/runtime/start.js` makes these values, and the program started before the app asks (`early`, for the first
worker) is the same ones.

The add-ons of a bundle are the ones linked into the program, named `builtin:<name>@<version>` in it. A bundle that needs another is built with a warning,
and the code that uses that add-on throws by its name. `bare.wasm --linked` prints one `<name>@<version>` a line: what is linked in.

`bare` is the runtime's version, which `Sidecar.versions` answers; a site without it is still good. `linked.json` stands beside a released `bare.wasm` and
is what the plugin reads:

```json
{ "sha256": "<hex>", "bare": "1.41.0", "linked": ["bare-fs@4.10.0", "sodium-native@5.5.0"] }
```

A scoped add-on is written `scope__name@<version>`, as the program registers it.

**An add-on's JavaScript and its binding belong together.** A package keeps semantic versions for what an app calls, not for what its own JavaScript calls in
its binding: `rocksdb-native` 3.19's JavaScript over the binding of 3.21 fails at the first write. So:

- The program answers an add-on only at exactly the version that is linked; any other is `ADDON_NOT_FOUND`, with a message that names the linked one.
- Beside `bare.wasm` and `linked.json` a release holds `packages/<scope__name>/`: the published files of each linked package at the linked version, without its
  prebuilds, tests and build files.
- A build of a site that meets such a package at another version of the same major takes the package from there, for every importer, and says both versions. If the
  linked version is not in the range a dependent asks, it warns, naming the dependent and the range. An older major is taken where `plugin/majors.js` names
  it; any other is a warning, and its code throws by the add-on's name.
- Beside `packages/` a release holds `needs/<scope__name>/`: the JavaScript the linked packages depend on that is no linked package itself. A build takes from
  there what an app has in no version that fits, and places it where npm would.
- The add-ons a page has for its own thread (C10) are programs of their own, with their own versions (`page/deps.json`), and the page gets each package's
  JavaScript with its program. The two storage add-ons are the program's own, at the linked versions.

## C8. The host's Intl

`(import "orivon_32v1" "intl" (func (param i32 i32 i32 i32 i32 i32) (result i32)))`, in C:

    __attribute__((import_module("orivon_32v1"), import_name("intl")))
    int orivon_intl(int op, int handle, const void *in, uint32_t in_length, void *out, uint32_t out_length);

- A program asks first whether it is there: number 1000000 of `syscall` answers a bit for each function beside it, 1 for `intl`. A host older
  than that answers `-ENOSYS`, and calling a function it lacks ends the program.
- Texts are UTF-16 at even addresses, lengths in units of 16 bits. The answer is 0 or more, or minus an errno of the sysroot: `-EBADF` for a
  handle that is not open or of another service, `-ENOSYS` for an operation or a service there is not, `-EFAULT` for a bad pointer. `-EINVAL`: Intl
  threw, and ANSWER then gives `["RangeError","its words"]`.
- An operation that answers a text answers its length and writes it to `out` if it fits; ANSWER writes one that did not.
- Handles belong to the thread that opened them and go with it.
- Operations: ANSWER 0, CLOSE 1, COMPARE 2 (`in` with the text in `out`: 0 less, 1 equal, 2 greater), SUPPORTED 3 and OPEN 4 (`handle` is the
  service; `in` is `{"locales":{"0":".."},"options":{..}}`), SEGMENT 5 (a Segmenter and a text, answers a handle), OFFSET 6 and LOCAL_OFFSET 7
  (seconds at UTC and at local time, high half in `handle`, low half in `in`; answers the offset in seconds plus 100000).
- Texts: CANONICAL 16, RESOLVED 17, FORMAT 18, PARTS 19, RANGE 20, RANGE_PARTS 21, SELECT 22, SELECT_RANGE 23, OF 24, PIECE_AT 25, PIECES_FROM 26,
  LOCALE 27, MAXIMIZED 28, MINIMIZED 29, CALENDARS 30, COLLATIONS 31, HOUR_CYCLES 32, NUMBERING_SYSTEMS 33, TIME_ZONES 34, TEXT_INFO 35, WEEK_INFO
  36, VALUES 37, DEFAULT_LOCALE 38, UPPER 39 and LOWER 40 (`handle` is az 0, el 1, lt 2, tr 3), ZONE_NAME 41. 18 to 24 take a JSON list of
  arguments: texts, numbers, null for undefined, `{"n":"NaN"}`, `{"b":"12"}` for a BigInt, `{"l":{"0":"a"}}` for a list, `{"o":{..}}` for an object.
- Services: Collator 1, NumberFormat 2, DateTimeFormat 3, PluralRules 4, RelativeTimeFormat 5, ListFormat 6, DisplayNames 7, Segmenter 8,
  DurationFormat 9.
- A number is never used again for something else.

## C9. A start before the app asks

`bare --wait <order> <bundle> <bytes>` links `<bundle>`, whose bytes it reads from `<bytes>`, runs none of it, reads `<order>` to its end and goes on as the command line written there, as JSON. A
program that takes the option says so in a custom section, `orivon.waits`, whose text is the option. The host answers `<order>` once the app asks for its worker; until then the
program may ask for no file of the app's but those two.

A **stand-in** is code that lets another part go on before the real one exists. Each prints `STAND-IN: <name>` once when it runs.

## C10. What a site holds for the page's own code

A page whose own code loads add-ons gets, under `orivon-plugins/orivon-bare-wasm/`, beside what a worker's site holds (C7), only the files of what it loads:

| What the page loads | Files |
|---|---|
| `udx-native`, `sodium-native`, `quickbit-native`, `simdle-native`, `crc-native`, `rabin-native` | `<name>.node.wasm` for each, and `PAGE-THIRD-PARTY-NOTICES` |
| `udx-native` | also `page-clock.js`, the Worker that keeps the time of a hidden tab |
| `rocksdb-native`, `fs-native-extensions` | `bare.wasm`, `storage.bundle` (the script that program runs), `page-locks.js` (the thread that holds the page's locks) and the notices |

A page with storage add-ons asks for the site's own files and `crossOriginIsolated`.

## C11. The programs for pictures, sound and video

Two programs hold everything of `bare.wasm` and more: `bare-pictures.tar.gz` every picture add-on, `bare-media.tar.gz` those and `bare-ffmpeg`. Each is an npm-style tarball of
`bare.wasm`, `linked.json`, `packages/`, `needs/` and `THIRD-PARTY-NOTICES`, a file of the package's release. The package pins them in `plugin/media.json` (in this repository, the
`media` of `packaging/program.json`): `{ file, url, sha256, addons }`, the smaller first.

- The plugin takes the first program that holds every add-on the bundles ask for, and ships it as `bare-pictures.wasm` or `bare-media.wasm` in place of `bare.wasm`; the page loads that name.
- A build takes the program from the cache, then the file from beside the project's `package.json`, then from beside the plugin's package, then downloads it. Bytes of another sha256 are refused.
- The cache is `ORIVON_BARE_CACHE`, else `$XDG_CACHE_HOME` or `~/.cache`, `~/Library/Caches` or `%LOCALAPPDATA%`, then `orivon-bare-wasm/`; one folder per sha256. A program that no build
  used for 60 days is removed by the next download, and so is what an unfinished download left a day before.
- Nothing is fetched in the page.
