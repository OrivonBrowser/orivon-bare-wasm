# The media pack: pictures, sound and video

Two programs with everything of `bare.wasm` and more, for apps that work with media. The plugin of the package chooses between them and `bare.wasm` by
what an app loads (`plugin/media.js`), and fetches them from the release page (`packaging/RELEASE.md`).

| Program | `addons` file | Holds beside `bare.wasm` |
|---|---|---|
| `dist/pictures/bare.wasm` | `addons.pictures.json` | `bare-jpeg`, `bare-png`, `bare-webp`, `bare-gif`, `bare-bmp`, `bare-ico`, `bare-image-resample`, `bare-tiff`, `bare-exif`, `bare-svg`, `bare-heif`, `bare-gpac`: every picture add-on, and no FFmpeg |
| `dist/bare.wasm` | `addons.json` | those and [bare-ffmpeg](https://github.com/holepunchto/bare-ffmpeg) |

These are the add-ons under [bare-media](https://github.com/holepunchto/bare-media), which loads each only where it is used, so its pictures work in the
first program.

```bash
. scripts/env.sh        # with BW_SYSROOTS naming the C library of libc/build.sh
BW_MORE=$PWD/packs/media SHIM=<checkout of orivon-shim> scripts/build.sh      # packs/media/dist/ and dist/pictures/
```

The build needs Meson, Ninja, CMake, a `cargo` of the computer's own, `pkg-config`, `git` and the network.

| File | What it is |
|---|---|
| `addons.json`, `addons.pictures.json`, `deps.json` | The add-ons and their sources. `lgpl` in `deps.json` is what `libraries.sh` fetches itself and writes the notices of |
| `libraries.sh` | What the add-ons take from a package manager elsewhere, built for WASIX into `<build>/media` |
| `patches/<add-on>/` | On WASIX the add-on links what `libraries.sh` or this build made |
| `parts.json` | Folders of the sources that are not compiled, for the notices |
| `tests/files-make.sh`, `tests/files.sh` | Real files decoded, scaled and encoded here and in native Bare, compared |

Each add-on's own suite: `PROGRAM=$PWD/packs/media/dist/bare.wasm tests/sweep.sh bare-jpeg bare-png ...`.

## Licences

No part is under the GPL or `nonfree`. libexif, libheif, libde265, GPAC and FFmpeg are under the LGPL: `THIRD-PARTY-NOTICES` names the exact source of each,
and this repository holds the script that builds them. H.264, HEVC and AAC are covered by patents in some countries: no licence from a patent pool comes with these programs.

Left out for their licence: x264 and x265. So **nothing here encodes H.264 or HEVC**; both are decoded. No HEIC or AVIF is written through `bare-heif`,
as the published add-on writes none either. AV1, VP8, VP9, Opus and FFmpeg's own AAC encoder are there.

## Changing an LGPL library and linking again

`deps.json` names each under `lgpl` with its address and sha256, and `libraries.sh` fetches and builds it.

1. Clone this repository at the tag of the release (`v<version>`), and prepare as `packaging/RELEASE.md` section Build a new program says (toolchain, C library).
2. Change the library: put your archive's address (a `file://` one works) and sha256 in `deps.json`, or add your change as a patch beside the ones `libraries.sh`
   gives `lgpl_source` for that name.
3. Run `BW_MORE=$PWD/packs/media SHIM=<checkout of orivon-shim> scripts/build.sh`. `libraries.sh` builds again what changed, and the program is linked with it, in
   `packs/media/dist/` (all of it) and `packs/media/dist/pictures/` (no FFmpeg).
4. Give a site your program, in the folder of the site: `ORIVON_BARE_PROGRAM=<this repository>/packs/media/dist/bare.wasm npx orivon-sdk build`.

## What differs from a native build

- No processor assembly and no SIMD: decoding takes 2 to 9 times as long as in native Bare, encoding 2 to 30 times.
- `bare-ffmpeg` has no input or output devices: no camera, microphone or speaker of the computer.
- `bare-ffmpeg` is written against a newer `libjstl` than the other add-ons, whose classes of the same names are laid out otherwise. Its patch gives its
  classes names of their own. Any two add-ons in one program with different `libjstl` layouts need this.
