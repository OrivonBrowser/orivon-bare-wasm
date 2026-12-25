# Media and science programs, unpatched

One recipe a program (`<name>.sh fetch linux host test-linux test-host`, sources pinned). "Here" is the program built with
our library and run on the host; "Linux" is the same release built by this computer's compiler. Test counts are N of M.

| Program | Builds without a patch | Own tests, Linux | Own tests, here | What differs, and whether a user notices |
|---|---|---|---|---|
| zlib-ng 2.2.4 | yes, CMake and its own configure | 70 of 70 | 3 of 3 (333 unit cases) | On wasm32 its own CMake leaves out the data and tool tests. Nothing a user sees. |
| libjpeg-turbo 3.1.1 | yes | 331 of 331 | 323 of 323 | No SIMD, so slower. Tests run in parallel write the same files; the runner now takes that. |
| libarchive 3.8.1 | yes, with fork | 848 of 848 | 818 of 848 | See below. |
| PROJ 9.6.2 | yes, but `test_fork` (needs fork) | 60 of 61 | 59 of the 60 that pass on Linux | SQLite must be compiled with `-DSQLITE_THREADSAFE=1`. |
| SDL 2.32.8, dummy drivers | yes, with fork, no Vulkan, `-DHAVE_LINUX_INPUT_H=0` | 17 of 17 | 17 of 17 (two past SDL's 10 s under load, passing alone) | Its audio tests need `ORIVON_CALL_CASTS=1`: a callback is called through a pointer of another type. |
| ImageMagick 7.1.1-47 | yes, with fork, without Magick++ | 87 of 87 (50 without Magick++) | 48 of 50 | 2 cases hand the program a descriptor the native shell opened, which the test wrapper cannot do. Validate runs for minutes. |
| libpng 1.6.44 | yes, static or shared | 32 of 32 | 31 of 32 | `pngvalid --size` frees a list by recursion deeper than the engine's call stack. |
| GoogleTest 1.15.2 | with fork | not measured | not measured | Built for Linux it calls `fork()`, which a build with C++ exceptions has not: there, build it with `-U__linux__`. |
| FFmpeg 7.1.1 | yes (`--disable-stripping`) | 1539 of 1539 | 1511 of 1511 run | A real conversion gives byte for byte what Linux gives with `-cpuflags 0`. |

The 28 FATE targets not run here loop over every pixel format (`filter-pixfmts-*`, `pixfmt-*`), one program a format,
and take hours. PROJ was taken of GDAL or PROJ. FFmpeg's exit status for an error is the sysroot's errno, not Linux's number.

## libarchive: what still fails here

- Character sets: the tests named CP1251, CP866 and CP932 take a locale by its Windows name (`Russian_Russia`), which the
  library accepts and answers with UTF-8; Linux refuses it and the test skips itself.
- A hard link to a symbolic link is a copy of the link.
- 7-Zip LZMA, and encrypted ZIP: liblzma and OpenSSL were not built for it.
- Holes: no file has any, so the two sparse tests report none.
- `write_disk_secure744`: a relative path of almost `PATH_MAX` under a deep folder is ENAMETOOLONG.
- `bsdtar_test_copy`: many processes over a deep tree; not finished after 20 minutes, so its result is not known.
- The three fuzz tests and `test_sparse_basic` did not end within 300 s on a machine at many times its load.

## Behaviour mended on the way

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| getcwd(NULL, size) | full | Allocates the buffer, of the size asked for or as long as the path. |
| chdir through a symbolic link | full | The working folder is where the link leads, and relative names are looked up there. |
| setlocale with another character set | full | A locale such as `ru_RU.KOI8-R` is refused, so a program does not take UTF-8 for it. |
| setlocale with a name no system has | different | A name without a character set is accepted and means UTF-8. |
| linux/magic.h | full | Every file system number is there. |
| linux/fs.h inode flags | full | Every `FS_*_FL` is there. |
| st_ino | full | Fits 53 bits, so a program that keeps it signed reads it whole. |
| __linux__ and __unix__ | full | Both are defined, as on Linux, so a program takes its Linux code by itself. |
| linux/joystick.h | full | The kernel's header is there; no joystick device is. |
