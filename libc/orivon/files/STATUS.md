| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| fchdir | full | Moves the working folder to an open folder, as on Linux. |
| sync, syncfs, sync_file_range | different | What this program family has open is written through; nothing else on the computer is the program's to flush. |
| copy_file_range, sendfile | full | Copies between files, or from a file to anything writable, as on Linux. |
| splice, tee, vmsplice | full | Move bytes between pipes and files with Linux's errors. |
| getdents, posix_getdents, readdir_r | full | List a folder; `struct dirent` has `d_off` and `d_reclen`, as on Linux. |
| O_ flags, fcntl commands as numbers | full | Linux's numbers: `open(path, 2)`, `flags & 3`, `F_DUPFD` 0 and `F_GETLK` 5 mean what they mean on Linux. |
| d_type, IFTODT, DTTOIF | full | Linux's numbers, so `st_mode >> 12` is the entry's type. |
| Objects built elsewhere (Rust, prebuilt C++) | full | The plain symbols keep their own numbers and earlier `struct dirent`; std::filesystem lists and removes folders. |
| errno values | different | Error numbers are WASI's, not Linux's; a program that compares names is not affected, one that writes digits is. |
| Constants that keep WASI's numbers | different | AF_, SOCK_ types, SOL_SOCKET, SO_, POLL bits, RTLD_GLOBAL, AT_ flags differ from Linux's numbers; write them by name. |
| dlsym of open, fcntl, socket, select, epoll | full | A function looked up by name is the one a program's own call reaches, so ctypes and plugins pass Linux's numbers. |
| preadv2, pwritev2 | different | Offsets and RWF_APPEND, DSYNC and SYNC work; RWF_NOWAIT and HIPRI are accepted and change nothing. |
| readahead, posix_fadvise | full | Accepted; there is no cache to steer. |
| ftw | full | Walks a tree and calls the function for each entry. |
| fexecve | different | A program file the site ships runs by its path, not from an open descriptor; a copy runs. |
| eaccess, euidaccess, get_current_dir_name, tmpnam, tempnam | full | As on Linux. |
| mkfifo, mkfifoat, mknod | limit | Named pipes and plain files work; a FIFO is gone when the program family ends, and device nodes are refused with EPERM. |
| O_PATH | full | A descriptor that names a file, for fstat, the *at calls and fchdir. |
| O_TMPFILE | different | An unnamed file, named later through /proc/self/fd; in the site's files it has a hidden name until then. |
| O_NOATIME, O_DIRECT, O_NDELAY, O_LARGEFILE, O_ASYNC | different | Accepted; no access times are skipped, no alignment is asked, and O_ASYNC sends no signal. |
| `pipe2` with O_DIRECT | different | EINVAL: a pipe keeps no packets. |
| F_DUPFD_QUERY | full | Says whether two descriptors are one open file. |
| memfd_create and seals | full | A file in memory with seals, mapped, read and reopened through /proc/self/fd. |
| SEEK_DATA, SEEK_HOLE | full | As on a Linux file system without holes: all data, one hole at the end. |
| fallocate | limit | Extends, zeroes and punches; KEEP_SIZE reserves nothing; collapsing and inserting ranges are EOPNOTSUPP. |
| renameat2 RENAME_EXCHANGE | different | Swaps through a third name, so another program can see one name missing for a moment. |
| statfs, fstatfs, statvfs, fstatvfs | different | Each mount says its type; room is the browser's estimate for the site. |
| chroot, mount, umount, umount2, pivot_root, quotactl, swapon, swapoff, acct | full | Refused with EPERM, as to any ordinary user; `quotactl` of a kind of quota there is not with EINVAL. |
| name_to_handle_at, open_by_handle_at | different | No file system gives handles: EOPNOTSUPP, and EPERM to open one. |
| sys/mount.h, sys/swap.h, sys/quota.h, sys/acct.h, aio.h | full | Headers are there. |
| aio_read, aio_write, aio_fsync, aio_error, aio_return, aio_suspend, aio_cancel, lio_listio | full | Run on threads; a completion signal carries the value the program gave. |
| F_GETLK, F_SETLK, F_SETLKW, F_OFD_*, lockf, flock | limit | Work within a family; between tabs one kernel locks a file at a time. |
| Top folder listing | needs orivon | A file only the page wrote at the top is not listed until the program meets its name. |
| FIEMAP ioctl | full | EOPNOTSUPP, as on a file system that cannot tell extents. |
| renaming or removing the working folder | full | Relative names go on working after a rename by any program; a removed folder has no name. |
| many small writes | limit | Each write is one trip to the store, in order: about 50,000 `pwrite` calls take some seconds. |
| `/dev/fd`, `/dev/stdin`, `/dev/stdout`, `/dev/stderr` | full | Links into `/proc/self/fd`, whose entries are links; `find /` walks the tree without going into them. |
| `link` of a symbolic link | full | A second name of the link itself: same inode, two links; `AT_SYMLINK_FOLLOW` names the target. |
| C++ `std::filesystem` | full | Names every kind of file, sockets and named pipes too; `remove_all` removes them. |
| `d_type` of a socket (`readdir`, `scandir`) | full | `DT_SOCK`, not `DT_FIFO`. |
| A link in a `wasix-run --dir` folder | full | Runs where the file it leads to would. |
| F_DUPFD past the limit | full | EINVAL at or over `RLIMIT_NOFILE`, EMFILE when every number under it is taken, after `fork` and `exec` too. |
| rmdir of a name ending in "." | full | EINVAL, as on Linux; a folder opened with `O_CREAT` is EISDIR. |
| vfork in a program with threads | full | The child leaves the parent's locks and asynchronous requests alone, and no `pthread_atfork` handler runs. |
| fstat of eventfd, epoll, timerfd | full | No file type and mode 0600, as Linux's nameless inodes. |
| Names a disk elsewhere refuses (`aux.c`, `con`, `a\b`, `c:x`, blanks, control characters, not UTF-8) | full | Every name Linux takes is made, listed, renamed, linked, run and removed; the disk holds some under other characters. |
| `Name` and `name` are two files | different | On Windows and macOS disks they are one file, as for any program there; git sees it and sets core.ignorecase. |
| A name of 255 bytes with characters kept under others | limit | A character kept under another takes three of the disk's 255 bytes, so such a long name can be ENAMETOOLONG. |
| chdir | full | Keeps the folder's own name, so `cd ..` and removing what was left does not break relative paths. |
| many small writes | limit | Each write is one trip to the store, in order: 50,000 `pwrite` calls take some seconds, about half of it the store's own write. |
| `readv`, `writev` and their relatives: lengths | full | Over `IOV_MAX` buffers or a negative length answers `EINVAL`, a null buffer `EFAULT`, as on Linux. |
| `pread` of a write-only file | full | Answers `EBADF`. |
| `fstat` of a removed folder held open | full | Answers, with no link left, as on Linux; GNU tar says "File removed before we read it". |
| File types in a program built earlier | full | `stat` and `mknod` of a pipe or socket keep the numbers that program was built with. |
