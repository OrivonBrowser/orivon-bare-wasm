# Programs nobody had prepared for: media and science

Each is an unpatched release built with our library by its own build system (`--host=wasm32-wasi`, or CMake with
`libc/orivon/programs/serve/wasix.cmake`, or meson with a cross file) in the default position-independent build, then used on
the host and compared with the same work on Linux.

| program | version | result |
|---|---|---|
| FLAC | 1.5.0 | runs: encodes, verifies and decodes byte for byte, through pipes too |
| mpg123 | 1.33.7 | runs, with `--enable-modules=no` (its libtool cannot make modules for this target); 16-bit output equals Linux's in length |
| Opus, opusenc, opusdec, opusinfo | 1.6.1, 0.2 | runs; opusfile needs `--disable-http` without OpenSSL |
| x264 | 165 | runs, but a person has to set `ORIVON_CALL_CASTS=1`: its threads are called through a pointer of another type. Same frames as Linux |
| x265 | 4.2 | runs; the stream decodes to 52 dB PSNR of the source |
| LAME | 4.0 | runs, same size as Linux; does not build with a compiler newer than the release (`CC="wasixcc -std=gnu17 -Wno-implicit-function-declaration"`) |
| Vorbis tools, oggenc, oggdec | 1.4.3 | runs, after our library answered a name of its own (`res_init`) as Linux does |
| libaom, aomenc, aomdec | 3.14.1 | runs, built with fork (its bundled gtest calls it) |
| libvpx, vpxenc, vpxdec | 1.16.0 | runs |
| dav1d | 1.5.4 | runs, same checksum as Linux |
| libwebp, cwebp, dwebp | 1.6.0 | runs; its configure needs `PATH` to the prefix and `LIBS=-lz` for a static libpng, as on Linux |
| libheif, heif-enc | 1.23.4 | runs |
| Frotz, frotz and dfrotz | 2.55 | runs full screen and as a pipe, with `SOUND_TYPE=none` |
| Stockfish | 18 | runs with threads; `-DNNUE_EMBEDDING_OFF` (its `incbin` assembly has no wasm form), so the nets lie beside it |
| SQLite shell | 3.53.4 | runs, WAL too; its source takes `__wasi__` for a system without `mmap` and needs `-include sys/mman.h` |
| SoX | 14.4.2 | does not build: `formats.c:425: FIX NEEDED HERE`, as on a Linux with musl |
| ncurses, tput | 6.6 | runs |
| Graphviz, dot | 14.1.2 | runs; its CMake's `find_library(m)` needed our toolchain file mended. Label widths differ a little (other font metrics) |
| MuPDF, mutool | 1.26.3 | crashed on drawing (`exception stack overflow!`): `sigsetjmp` named its buffer twice. Mended: it now renders pixel for pixel as Linux (`HAVE_OBJCOPY=no`) |
| GEOS | 3.14.1 | the library builds; its tests and `geosop` do not: `FE_INVALID`, `FE_DIVBYZERO`, `FE_INEXACT` undeclared (wasm has no floating point exception flags) |
| doxygen | 1.15.0 | does not build: its bundled SQLite, taking `__wasi__`, includes no `sys/mman.h` |
| groff | 1.24.1 | does not build: `pre-html.cpp` uses both `fork` and C++ exceptions, and no build has both |
| whisper.cpp | 1.8.2 | does not build: `ggml.c` calls `fork` (backtraces) in a C++ program that needs exceptions |
| Ghostscript | 10.07.0 | runs: PostScript to PDF, text out, the prompt. Built with fork; needed `mkstemp64` declared, now mended |
| FluidSynth | 2.6.0 | runs: renders a MIDI file through a SoundFont to WAV; its CMake passes `-Wl,--as-needed`, now taken |
| PROJ, proj and cs2cs | 9.8.1 | runs, same coordinates as Linux (`-DENABLE_TIFF=OFF` for a static libtiff, `-DENABLE_CURL=OFF`) |
| Poppler | 26.07.0 | does not build: `sizeof` of an incomplete type `Array` in libc++'s `unique_ptr` |
| espeak-ng | 1.52.0 | compiles, then its CMake runs the built program through `cmake -E env`, without the emulator; data not made |
| TeX, SoX-ng, OpenCV, GDAL, Tesseract, llama.cpp, DOSBox, NetHack, TiMidity | | not finished: no result |
| ExifTool on Perl | | not finished: Perl was still configuring |

## Open

- A C++ program that uses both exceptions and `fork` builds in neither build (groff, whisper.cpp).
- `<fenv.h>` has no `FE_INVALID` and the rest (GEOS).
- SQLite's own source leaves `sys/mman.h` out where `__wasi__` is defined and then uses it (SQLite, doxygen).
- x264 needs `ORIVON_CALL_CASTS=1`.
- `tiffinfo` prints the note about shared mappings although it only reads through its mapping.
