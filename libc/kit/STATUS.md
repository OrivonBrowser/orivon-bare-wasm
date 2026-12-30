# libc/kit: what a developer downloads

`make.sh <out>` makes the archives, `prove.sh <archive> <shim package>` proves one; `GUIDE.md` is what the developer reads.

| name | state | what a developer reads |
|---|---|---|
| Archive for linux-x64 | full | 18 MB; unpacks anywhere, a path with a blank too; `orivon-setup` fetches the pinned compiler once, about 210 MB |
| Archives for darwin-arm64 and darwin-x64 | limit | Made with the same sysroots and pinned compiler; not yet run on a Mac |
| `orivon-cc`, `orivon-c++`, `orivon-ar`, `orivon-ranlib`, `orivon-nm`, `orivon-pkg-config` | full | `ORIVON_BUILD` or `--orivon-build=` chooses the build |
| `orivon-configure` | full | autoconf gets the target and measured answers; an old `config.sub` is taught the target name |
| `orivon-cargo` | full | Your own cargo with Rust's own compiler (`orivon-setup rust`, about 120 MB) and a standard library of the kit's (`rust/`), for which a program is a Linux one; `ORIVON_BUILD=fork` for `fork()`; a crate's C code goes through `orivon-cc`. Not yet run on a Mac |
| `share/orivon.cmake`, `share/orivon.meson` | full | CMake and Meson cross builds for zlib-using programs |
| `fork` or a shared library in a build without it | full | The error names the build to use |
| `wasix-run` from orivon-shim | full | `npm install --global` or `npx`; needs Node 24 |
| Archive licences | full | `licenses/README` says which text covers which files; `make.sh` stops on a header with a copyright line that no line covers. This repository's own code carries MIT |
| `examples/` | full | bash, git, SQLite, curl with OpenSSL, c-ares and CPython build with the kit alone; of their own tests only c-ares's were run again (1036 of 1042, the six left are the ICMP ones) |
| A program's page in an Orivon tab | full | The guide's snippet run in a real tab; the manifest needs `crossOriginIsolated` |
| A test script that starts a program by its path | different | The computer does not run WebAssembly: `make check LOG_COMPILER=wasix-run`, ctest and meson test do |
