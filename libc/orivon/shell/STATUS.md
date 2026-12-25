# shell

The programs every Linux has, for a site that ships none: dash at `/bin/sh`, toybox's utilities in `/bin` and `/usr/bin`, and DejaVu Sans. `programs/build.sh` builds them.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| `system`, `popen`, `pclose` | full | As on Linux, with the caller's environment; `/bin/sh` is there though the site ships none. |
| `wordexp` with a command substitution | full | Runs the command with `/bin/sh`, as on Linux. |
| `execvp`, `execlp` of a script with no `#!` line | full | Runs it with `/bin/sh`; `execve` and `posix_spawn` refuse it, as on Linux. |
| `#!/bin/sh`, `#!/usr/bin/env` scripts | full | Run, with the line's argument, also when one script starts another. |
| `/bin/sh` | full | dash, as on Debian and Ubuntu. A site's own file there comes first. |
| POSIX utilities in `/bin` and `/usr/bin` | different | toybox: `diff` writes only the unified form; `bc`, `ed`, `join`, `m4`, `make`, `pax`, `pr` and other rare ones are missing. |
| `/usr/bin/env` | full | As on Linux. |
| Site without the files | limit | A program fails as if `/bin/sh` were missing, and the console says what to add to the build. |
| `/usr/share/fonts`, `/etc/fonts/fonts.conf` | different | One font, DejaVu Sans, for every family; the computer's own fonts are out of reach. |
| `dd`, `sed -i`, `ps`, `top` ending or signalled | full | End and report as on Linux, `dd seek=` included. |
| toybox's own tests | checked | 1651 of the 1673 assertions that pass with toybox on Linux pass on the host; `chmod`'s were left out. |
| `ls -i` | different | toybox prints the low 32 bits of a file's number, as on 32-bit Linux; `stat` prints it whole. |
