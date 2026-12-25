# Who owns a file, what it allows, when it changed

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| open and mkdir modes, umask | full | A new file or folder gets the mode asked for less the umask, kept across visits. |
| mkstemp, mkostemp, mkdtemp modes | full | 0600 and 0700, as on Linux. |
| chmod, fchmod, fchmodat, fchmodat2, lchmod | full | The mode is kept across visits; Node programs of the site read it too. |
| Access checks on open, names and search | full | EACCES as Linux answers an ordinary user; chmod 000 blocks access. |
| access, faccessat, faccessat2, eaccess, euidaccess | full | R_OK, W_OK and X_OK answered from the mode; files the site serves are read-only. |
| Running a file (exec, posix_spawn, PATH) | full | A file a program wrote needs chmod +x; a module the site serves runs as it is. |
| set-id and sticky bits | different | Kept and reported; they change nothing about who runs or who may remove. |
| stat, lstat, fstat, fstatat | full | Mode, owner, links, blocks, device for each mount and times are answered. |
| statx | different | As stat; the birth time of a file nothing has changed is its last write. |
| st_nlink of a folder | different | Always 1, as on btrfs: folders are not counted from their subfolders. |
| st_atime | different | Moves only when set; reading a file does not move it. |
| chown, fchown, lchown, fchownat | full | To your own user and group succeeds, to anybody else EPERM. |
| setuid, setgid, seteuid, setegid, setreuid, setregid, setresuid, setresgid | full | To an id you already have succeeds, otherwise EPERM. |
| getresuid, getresgid | full | The one user. |
| getgroups | full | Lists the user's own group, as Linux does for a user in no other. |
| setfsuid, setfsgid | full | Answer the id there is; no other can be taken. |
| setgroups, initgroups | full | EPERM, as for an ordinary user. |
| issetugid | full | 0: nothing raises what a program may do. |
| capget, capset | full | No capabilities; setting any is EPERM. |
| utime, utimes, utimensat, futimens, futimes, lutimes | full | Kept to the nanosecond across visits, until the file is next written. |
| link, linkat | full | Two names of one file on the site's files, /dev/shm and /tmp; EXDEV between mounts. |
| Extended attributes (all 12 calls) | full | user.* is kept with the file, up to about 4 KB a file, as ext4. |
| sys/xattr.h, sys/fsuid.h | full | Present. |
| POSIX ACLs (system.posix_acl_*) | different | EOPNOTSUPP, as a file system without ACLs; cp and tar carry on. |
| times before 1970 | full | Kept and read back to the nanosecond. |
| linkat across file systems | full | EXDEV, from and to `/proc`, `/dev` and `/dev/shm`. |
| size of a folder | full | 4096 and 8 blocks, and a file counts whole 4096-byte blocks, so `ls -l` and `du` add up as on ext4. |
