# What a program does in the files and folders the person picked

The host's alone (`src/shim/wasix/kernel/picked/` of orivon-shim): the library has nothing of it.

| name | state | what a program sees |
|---|---|---|
| picked paths in a program | full | The page's `/orivon/picked/<id>` paths work as `cwd` and arguments, for child programs too, and picks made while it runs. |
| picked paths from a forked child or thread | different | A program a forked Node child or a thread starts finds nothing there: start it from the page. |
| picked paths for preview1 and 0.2 programs | limit | Only WASIX programs see picks. |
| pick given back, or page gone | full | Paths are `ENOENT` and open files `EIO`, as on a disk that was pulled out. |
| reading, writing, listing, renaming, removing | full | As on Linux, straight to the person's folder; what other programs change there is seen. |
| rename or link across the folder's edge | full | `EXDEV`, as between two disks: `mv` copies. |
| symlink, link, mkfifo, Unix socket file | different | `EPERM`, as on a FAT disk. Git sets `core.symlinks=false` in repositories it makes there. |
| chmod, modes | limit | Files show 0644 and folders 0755; changing them is `EPERM`, as on a FAT disk. |
| running a program file from the folder | limit | `./run.sh` is "Permission denied"; `sh run.sh` runs. |
| existing repositories with executables or symlinks | limit | Git lists executable files as mode changes and symlinks as type changes; `core.filemode=false` hides the first. |
| chown to yourself, utime, touch | full | Succeed. Dates set hold while the program and its children run, and are not written to the folder. |
| extended attributes, O_TMPFILE | different | `EOPNOTSUPP`, as on a FAT disk. |
| flock, fcntl locks | full | Work between the programs of one family; programs outside the browser see none. |
| mmap shared | full | As on the app's own files. |
| SQLite | full | Rollback journal works; WAL needs `locking_mode=exclusive`, as in the app's own files in this build. |
| /orivon/picked | full | Lists this page's picks only; nothing is made there. |
| speed | limit | One call per file looked at, at the site's file rate: about 20 ms a file, as for the app's own files. |
